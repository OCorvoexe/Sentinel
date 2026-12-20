#include "history.h"
#include <sqlite3.h>
#include <stdexcept>

namespace sentinel {
namespace {
void execute(sqlite3 *db,const char *sql) {
  if(sqlite3_exec(db,sql,nullptr,nullptr,nullptr)!=SQLITE_OK)
    throw std::runtime_error(sqlite3_errmsg(db));
}
class Query {
  sqlite3_stmt *stmt=nullptr;
public:
  Query(sqlite3 *db,const char *sql) {
    if(sqlite3_prepare_v2(db,sql,-1,&stmt,nullptr)!=SQLITE_OK)
      throw std::runtime_error(sqlite3_errmsg(db));
  }
  ~Query() { sqlite3_finalize(stmt); }
  Query(const Query&)=delete;
  void bind(int pos,int64_t value) {
    if(sqlite3_bind_int64(stmt,pos,value)!=SQLITE_OK) throw std::runtime_error("bind integer");
  }
  void bind(int pos,const std::string &value) {
    if(sqlite3_bind_text(stmt,pos,value.c_str(),-1,SQLITE_TRANSIENT)!=SQLITE_OK)
      throw std::runtime_error("bind text");
  }
  bool next() {
    int rc=sqlite3_step(stmt);
    if(rc!=SQLITE_ROW && rc!=SQLITE_DONE)
      throw std::runtime_error(sqlite3_errmsg(sqlite3_db_handle(stmt)));
    return rc==SQLITE_ROW;
  }
  int64_t number(int col) const { return sqlite3_column_int64(stmt,col); }
  std::string text(int col) const {
    auto *value=sqlite3_column_text(stmt,col);
    if(!value) throw std::runtime_error("empty column");
    return reinterpret_cast<const char*>(value);
  }
};
}

History::History(const char *path) {
  try {
    if(sqlite3_open(path,&db)!=SQLITE_OK) throw std::runtime_error(sqlite3_errmsg(db));
    sqlite3_busy_timeout(db,2000);
    execute(db,R"(
      PRAGMA foreign_keys=ON;
      CREATE TABLE IF NOT EXISTS messages(
        id INTEGER PRIMARY KEY, sender INTEGER NOT NULL, body TEXT NOT NULL, sent INTEGER NOT NULL);
      CREATE TABLE IF NOT EXISTS direct(
        msg INTEGER PRIMARY KEY REFERENCES messages(id), recipient INTEGER NOT NULL);
      CREATE TABLE IF NOT EXISTS copies(
        member INTEGER NOT NULL, msg INTEGER NOT NULL REFERENCES messages(id),
        opened INTEGER, acknowledged INTEGER NOT NULL DEFAULT 0, PRIMARY KEY(member,msg));
      CREATE INDEX IF NOT EXISTS by_message ON copies(msg);
      CREATE INDEX IF NOT EXISTS unread ON copies(member) WHERE opened IS NULL;
    )");
  } catch(...) { sqlite3_close(db); throw; }
}
History::~History() { sqlite3_close(db); }

void History::send(int sender,const std::string &body,unsigned recipients,int peer) {
  if(peer < -1 || peer>=int(names.size()) || peer==sender) throw std::invalid_argument("recipient");
  if(peer>=0) recipients &= 1u<<peer;
  execute(db,"BEGIN IMMEDIATE");
  try {
    Query insert(db,"INSERT INTO messages(sender,body,sent) VALUES(?,?,unixepoch())");
    insert.bind(1,sender);
    insert.bind(2,body);
    insert.next();
    auto id=sqlite3_last_insert_rowid(db);
    if(peer>=0) {
      Query dm(db,"INSERT INTO direct VALUES(?,?)");
      dm.bind(1,id);
      dm.bind(2,peer);
      dm.next();
    }
    for(unsigned i=0;i<names.size();++i) {
      bool own=i==static_cast<unsigned>(sender);
      if(!own && !(recipients & (1u<<i))) continue;
      Query copy(db,"INSERT INTO copies(member,msg,opened) VALUES(?,?,CASE WHEN ? THEN 0 END)");
      copy.bind(1,i);
      copy.bind(2,id);
      copy.bind(3,own);
      copy.next();
    }
    execute(db,"COMMIT");
  } catch(...) { execute(db,"ROLLBACK"); throw; }
}

// Messages predating direct conversations have no direct row and remain in the group.
static constexpr char thread_filter[]=R"(
 FROM copies c JOIN messages m ON c.msg=m.id LEFT JOIN direct d ON d.msg=m.id
 WHERE c.member=?1 AND ((?2=-1 AND d.msg IS NULL) OR
 (d.msg IS NOT NULL AND CASE WHEN m.sender=?1 THEN d.recipient ELSE m.sender END=?2))
)";
int History::count(int member,int peer,bool unread) const {
  const auto sql=std::string("SELECT count(*)")+thread_filter+(unread?" AND c.opened IS NULL":"");
  Query q(db,sql.c_str());
  q.bind(1,member);
  q.bind(2,peer);
  q.next();
  return q.number(0);
}

std::vector<Message> History::fetch(int member,int peer,int offset) const {
  const auto sql=std::string("SELECT m.id,m.sent,m.sender,m.body,c.opened,c.acknowledged")+
                 thread_filter+" ORDER BY c.msg DESC LIMIT ?3 OFFSET ?4";
  Query q(db,sql.c_str());
  q.bind(1,member);
  q.bind(2,peer);
  q.bind(3,visible);
  q.bind(4,offset);
  std::vector<Message> result;
  while(q.next()) {
    Message msg{q.number(0),q.number(1),static_cast<int>(q.number(2)),q.text(3)};
    if(msg.sender!=member) {
      msg.receipt.at(member)=q.number(5)?q.number(4):-1;
    } else {
      Query status(db,"SELECT member,CASE WHEN acknowledged THEN opened ELSE -1 END FROM copies WHERE msg=? AND member<>?");
      status.bind(1,msg.id);
      status.bind(2,member);
      while(status.next()) msg.receipt.at(status.number(0))=status.number(1);
    }
    result.push_back(msg);
  }
  return result;
}

void History::read(int member,const std::vector<Message> &messages,bool online) {
  if(messages.empty()) return;
  Query q(db,R"(UPDATE copies SET opened=unixepoch(),acknowledged=?
                WHERE member=? AND opened IS NULL AND msg IN (?,?,?))");
  q.bind(1,online);
  q.bind(2,member);
  for(int i=0;i<visible;++i) q.bind(i+3,i<int(messages.size())?messages[i].id:0);
  q.next();
}
void History::reconnect(int member) {
  Query q(db,"UPDATE copies SET acknowledged=1 WHERE member=? AND opened>0 AND acknowledged=0");
  q.bind(1,member);
  q.next();
}
}
