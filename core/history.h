#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include <random>

struct sqlite3;
namespace sentinel {
inline constexpr std::array names{"CORVO", "ALFA", "BRAVO", "ECO"};
inline constexpr int visible = 3;
struct Channel {
  int latency_ms=0;
  int loss_percent=0;
};
struct Message {
  int64_t id, sent;
  int sender;
  std::string body;
  // Zero denotes no delivery, -1 delivered, positive values are read timestamps.
  std::array<int64_t,names.size()> receipt{};
  // -1: no queue entry, otherwise the number of dropped attempts.
  std::array<int,names.size()> retries{{-1,-1,-1,-1}};
};
class History {
  sqlite3 *db = nullptr;
  sqlite3 *bus = nullptr;
  int device = -1;
  void forward_reads();
  std::mt19937 random{std::random_device{}()};
public:
  explicit History(const char *path);
  ~History();
  History(const History&)=delete;
  History& operator=(const History&)=delete;
  void attach(const std::string &directory,int member);
  int64_t version() const;
  int64_t send(int sender,const std::string &body,unsigned recipients,int peer,bool queued);
  bool drain(unsigned online,const Channel &channel,int64_t now);
  int pending(int sender,int64_t id=0) const;
  int position(int member,int peer,int64_t id) const;
  int count(int member,int peer,bool unread=false) const;
  std::vector<Message> fetch(int member,int peer,int offset) const;
  void read(int member,const std::vector<Message> &messages,bool online);
  void reconnect(int member);
};
}
