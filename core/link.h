#pragma once
#include <string>

namespace sentinel {
// The kernel releases all three ranges when the owning process exits.
class Link {
  int fd=-1;
  int device;
  void set(int range,bool enabled);
  bool held(int range,int member) const;
public:
  explicit Link(const std::string &directory,int device);
  ~Link();
  Link(const Link&)=delete;
  Link& operator=(const Link&)=delete;
  void connect(bool on);
  void check_in();
  bool online(int member) const;
  bool checked(int member) const;
};
}
