#include "history.h"
#include <sqlite3.h>
#include <stdexcept>
#include <ctime>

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
  Query(sqlite3 *db,const std::string &sql):Query(db,sql.c_str()) {}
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
      CREATE TABLE IF NOT EXISTS outbox(
        msg INTEGER NOT NULL REFERENCES messages(id), recipient INTEGER NOT NULL,
        due INTEGER NOT NULL DEFAULT 0, retries INTEGER NOT NULL DEFAULT 0,
        PRIMARY KEY(msg,recipient));
      CREATE INDEX IF NOT EXISTS by_message ON copies(msg);
      CREATE INDEX IF NOT EXISTS unread ON copies(member) WHERE opened IS NULL;
    )");
  } catch(...) { sqlite3_close(db); throw; }
}
History::~History() {
  sqlite3_close(bus);
  sqlite3_close(db);
}

namespace {
std::string store(int index) { return "unit"+std::to_string(index)+"."; }

void insert_message(sqlite3 *conn,const std::string &prefix,int64_t id,int sender,
                    const std::string &body,int peer,int64_t sent) {
  Query insert(conn,"INSERT INTO "+prefix+"messages(id,sender,body,sent) VALUES(NULLIF(?,0),?,?,?)");
  insert.bind(1,id);
  insert.bind(2,sender);
  insert.bind(3,body);
  insert.bind(4,sent);
  insert.next();
  if(peer>=0) {
    Query dm(conn,"INSERT INTO "+prefix+"direct VALUES(?,?)");
    dm.bind(1,sqlite3_last_insert_rowid(conn));
    dm.bind(2,peer);
    dm.next();
  }
}
void copy_to(sqlite3 *conn,const std::string &prefix,int member,int64_t id,bool own) {
  Query copy(conn,"INSERT INTO "+prefix+"copies(member,msg,opened) VALUES(?,?,CASE WHEN ? THEN 0 END)");
  copy.bind(1,member);
  copy.bind(2,id);
  copy.bind(3,own);
  copy.next();
}
}

void History::attach(const std::string &directory,int member) {
  device=member;
  if(sqlite3_open((directory+"/link.sqlite3").c_str(),&bus)!=SQLITE_OK)
    throw std::runtime_error(sqlite3_errmsg(bus));
  sqlite3_busy_timeout(bus,3000);
  execute(bus,"PRAGMA foreign_keys=ON; CREATE TABLE IF NOT EXISTS sequence(id INTEGER NOT NULL)");
  // Attach in the same order in every process so simultaneous senders serialize.
  for(int i=0;i<int(names.size());++i) {
    auto file=directory+"/"+names[i]+".sqlite3";
    if(i!=device) { History ensure_schema(file.c_str()); }
    Query attach_db(bus,"ATTACH DATABASE ? AS unit"+std::to_string(i));
    attach_db.bind(1,file);
    attach_db.next();
  }
  std::string newest="0";
  for(int i=0;i<int(names.size());++i)
    newest+=",coalesce((SELECT max(id) FROM "+store(i)+"messages),0)";
  execute(bus,("BEGIN IMMEDIATE; INSERT INTO sequence SELECT 0 WHERE NOT EXISTS(SELECT 1 FROM sequence);"
               "UPDATE sequence SET id=max(id,"+newest+"); COMMIT").c_str());
}

int64_t History::version() const {
  Query q(db,"PRAGMA data_version");
  q.next();
  return q.number(0);
}

int64_t History::send(int sender,const std::string &body,unsigned recipients,int peer,bool queued) {
  if(peer < -1 || peer>=int(names.size()) || peer==sender) throw std::invalid_argument("recipient");
  if(peer>=0) recipients &= 1u<<peer;
  auto *conn=bus?bus:db;
  execute(conn,"BEGIN IMMEDIATE");
  try {
    int64_t id=0;
    if(bus) {
      Query seq(bus,"UPDATE sequence SET id=id+1 RETURNING id");
      seq.next();
      id=seq.number(0);
    }
    const auto sent=std::time(nullptr);
    const auto source=bus?store(device):std::string();
    insert_message(conn,source,id,sender,body,peer,sent);
    if(!bus) id=sqlite3_last_insert_rowid(conn);
    for(int i=0;i<int(names.size());++i) {
      if(i!=sender && !(recipients & (1u<<i))) continue;
      if(i!=sender && queued) {
        Query add(conn,"INSERT INTO "+source+"outbox(msg,recipient) VALUES(?,?)");
        add.bind(1,id);
        add.bind(2,i);
        add.next();
      } else {
        copy_to(conn,source,i,id,i==sender);
        if(bus && i!=sender) {
          insert_message(bus,store(i),id,sender,body,peer,sent);
          copy_to(bus,store(i),i,id,false);
        }
      }
    }
    execute(conn,"COMMIT");
    return id;
  } catch(...) { execute(conn,"ROLLBACK"); throw; }
}

int History::pending(int sender,int64_t id) const {
  Query q(db,"SELECT count(*) FROM outbox JOIN messages ON msg=id WHERE sender=?1 AND (?2=0 OR msg=?2)");
  q.bind(1,sender);
  q.bind(2,id);
  q.next();
  return q.number(0);
}

bool History::drain(unsigned online,const Channel &channel,int64_t now) {
  // Only the oldest packet per route can advance. Never hold a transaction while waiting.
  struct Packet {
    int64_t id,due,sent;
    int sender,recipient,peer,retries;
    std::string body;
  };
  std::vector<Packet> work;
  {
    Query q(db,R"(SELECT o.msg,o.due,m.sent,m.sender,o.recipient,coalesce(d.recipient,-1),
                         o.retries,m.body
                  FROM outbox o JOIN messages m ON m.id=o.msg LEFT JOIN direct d ON d.msg=o.msg
                  WHERE (o.msg,o.recipient) IN (SELECT min(q.msg),q.recipient FROM outbox q JOIN messages h ON h.id=q.msg
                                  GROUP BY h.sender,q.recipient))");
    while(q.next()) {
      const int from=q.number(3), to=q.number(4);
      if(!(online & (1u<<from)) || !(online & (1u<<to)) || q.number(1)>now) continue;
      work.push_back({q.number(0),q.number(1),q.number(2),from,to,int(q.number(5)),int(q.number(6)),q.text(7)});
    }
  }
  if(work.empty()) return false;
  auto *conn=bus?bus:db;
  const auto prefix=bus?store(device):std::string();
  execute(conn,"BEGIN IMMEDIATE");
  try {
    for(const auto &p:work) {
      // Claim each packet in the same transaction as the destination write.
      Query claim(conn,"DELETE FROM "+prefix+"outbox WHERE msg=? AND recipient=? AND due=?");
      claim.bind(1,p.id);
      claim.bind(2,p.recipient);
      claim.bind(3,p.due);
      claim.next();
      if(!sqlite3_changes(conn)) continue;
      const bool schedule=p.due==0 && channel.latency_ms>0;
      const bool dropped=!schedule && std::uniform_int_distribution<int>(0,99)(random)<channel.loss_percent;
      if(schedule || dropped) {
        const int retry_ms=dropped ? 1000 << std::min(p.retries,3) : 0;
        Query delay(conn,"INSERT INTO "+prefix+"outbox(msg,recipient,due,retries) VALUES(?,?,?,?)");
        delay.bind(1,p.id);
        delay.bind(2,p.recipient);
        delay.bind(3,now+channel.latency_ms+retry_ms);
        delay.bind(4,p.retries+int(dropped));
        delay.next();
        continue;
      }
      copy_to(conn,prefix,p.recipient,p.id,false);
      if(bus) {
        insert_message(conn,store(p.recipient),p.id,p.sender,p.body,p.peer,p.sent);
        copy_to(conn,store(p.recipient),p.recipient,p.id,false);
      }
    }
    execute(conn,"COMMIT");
    return true;
  } catch(...) { execute(conn,"ROLLBACK"); throw; }
}

// Messages predating direct conversations have no direct row and remain in the group.
static constexpr char thread_filter[]=R"(
 FROM copies c JOIN messages m ON c.msg=m.id LEFT JOIN direct d ON d.msg=m.id
 WHERE c.member=?1 AND ((?2=-1 AND d.msg IS NULL) OR
 (d.msg IS NOT NULL AND CASE WHEN m.sender=?1 THEN d.recipient ELSE m.sender END=?2))
)";
int History::position(int member,int peer,int64_t id) const {
  Query q(db,std::string("SELECT count(*)")+thread_filter+" AND c.msg>?3");
  q.bind(1,member);
  q.bind(2,peer);
  q.bind(3,id);
  q.next();
  return q.number(0);
}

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
      Query queued(db,"SELECT recipient,retries FROM outbox WHERE msg=?");
      queued.bind(1,msg.id);
      while(queued.next()) msg.retries.at(queued.number(0))=queued.number(1);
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
  q.bind(1,online && !bus);
  q.bind(2,member);
  for(int i=0;i<visible;++i) q.bind(i+3,i<int(messages.size())?messages[i].id:0);
  q.next();
  if(bus && online && sqlite3_changes(db)) forward_reads();
}
void History::forward_reads() {
  const auto local=store(device);
  execute(bus,"BEGIN IMMEDIATE");
  try {
    for(int i=0;i<int(names.size());++i) {
      if(i==device) continue;
      Query ack(bus,"UPDATE "+store(i)+"copies AS dest SET acknowledged=1,opened=src.opened "
        "FROM "+local+"copies AS src JOIN "+local+"messages AS m ON m.id=src.msg "
        "WHERE m.sender=? AND src.member=? AND src.opened>0 AND src.acknowledged=0 "
        "AND dest.member=src.member AND dest.msg=src.msg");
      ack.bind(1,i);
      ack.bind(2,device);
      ack.next();
    }
    Query finish(bus,"UPDATE "+local+"copies SET acknowledged=1 WHERE member=? AND opened>0 AND acknowledged=0");
    finish.bind(1,device);
    finish.next();
    execute(bus,"COMMIT");
  } catch(...) { execute(bus,"ROLLBACK"); throw; }
}
void History::reconnect(int member) {
  if(bus) { forward_reads(); return; }
  Query q(db,"UPDATE copies SET acknowledged=1 WHERE member=? AND opened>0 AND acknowledged=0");
  q.bind(1,member);
  q.next();
}
}
