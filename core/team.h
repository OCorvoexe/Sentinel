#pragma once
#include "history.h"
#include "link.h"
#include <memory>

namespace sentinel {
inline constexpr std::array phrases{"Tudo bem", "A caminho", "Ponto de encontro", "Aguardando"};
inline constexpr int max_bytes=120, group=-1;
inline constexpr int preview_chars=44;
enum class Page { team, chat, map, alerts, settings, count };
enum class View { list, thread, details, keyboard, quick };
struct Member {
  bool online=true, checked=false;
  std::array<std::string,names.size()> drafts;
};
struct Team {
  std::unique_ptr<Link> link;
  History history;
  std::array<Member,names.size()> members{};
  std::array<int,names.size()> badges{};
  int active=0, offset=0, selected=0, thread=0, key=0, layout=0;
  int total=0, unread=0, queued=0;
  Channel channel;
  static int64_t now_ms();
  Page page=Page::team;
  View view=View::list;
  std::string notice;
  std::vector<Message> chat;
  explicit Team(const char *path=":memory:");
  Team(const std::string &directory,int device);
  bool poll(int64_t now=now_ms());
  int peer(int row) const;
  std::string title() const;
  const std::string &draft() const { return members[active].drafts[thread]; }
  void load(bool keep_selection=false);
  void mark_visible();
  void navigate(int delta);
  void move(int delta);
  void switch_member();
  void toggle_link();
  void confirm();
  void back();
  void compose();
  void append(const std::string &value);
  void erase();
  void send();
  std::string letter(int index) const;
private:
  int64_t last_version=0;
  void publish(const std::string &body,int target,bool check);
};
}
