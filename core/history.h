#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

struct sqlite3;
namespace sentinel {
inline constexpr std::array names{"CORVO", "ALFA", "BRAVO", "ECO"};
inline constexpr int visible = 3;
struct Message {
  int64_t id, sent;
  int sender;
  std::string body;
  // Zero denotes no delivery, -1 delivered, positive values are read timestamps.
  std::array<int64_t,names.size()> receipt{};
};
class History {
  sqlite3 *db = nullptr;
  sqlite3 *bus = nullptr;
  int device = -1;
  void forward_reads();
public:
  explicit History(const char *path);
  ~History();
  History(const History&)=delete;
  History& operator=(const History&)=delete;
  void attach(const std::string &directory,int member);
  int64_t version() const;
  void send(int sender,const std::string &body,unsigned recipients,int peer);
  int position(int member,int peer,int64_t id) const;
  int count(int member,int peer,bool unread=false) const;
  std::vector<Message> fetch(int member,int peer,int offset) const;
  void read(int member,const std::vector<Message> &messages,bool online);
  void reconnect(int member);
};
}
