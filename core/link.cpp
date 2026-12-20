#include "link.h"
#include "history.h"
#include <fcntl.h>
#include <unistd.h>
#include <stdexcept>
#include <system_error>

namespace sentinel {
namespace {
enum Range { identity, connection, presence };

struct flock request(int range,int member,bool enabled) {
  struct flock lock{};
  lock.l_type=enabled?F_WRLCK:F_UNLCK;
  lock.l_whence=SEEK_SET;
  lock.l_start=range*names.size()+member;
  lock.l_len=1;
  return lock;
}
}
Link::Link(const std::string &directory,int member):device(member) {
  fd=open((directory+"/devices.lock").c_str(),O_RDWR|O_CREAT|O_CLOEXEC,0600);
  if(fd<0) throw std::system_error(errno,std::generic_category(),"devices.lock");
  try {
    set(identity,true);
  } catch(...) {
    close(fd);
    throw;
  }
}
Link::~Link() { close(fd); }

void Link::set(int range,bool enabled) {
  auto lock=request(range,device,enabled);
  if(fcntl(fd,F_OFD_SETLK,&lock)==0) return;
  if(range==identity && (errno==EAGAIN || errno==EACCES))
    throw std::runtime_error(std::string(names.at(device))+" já está em uso");
  throw std::system_error(errno,std::generic_category(),"device lock");
}
bool Link::held(int range,int member) const {
  auto lock=request(range,member,true);
  if(fcntl(fd,F_OFD_GETLK,&lock)<0)
    throw std::system_error(errno,std::generic_category(),"device state");
  return lock.l_type!=F_UNLCK;
}
void Link::connect(bool on) {
  set(presence,false);
  set(connection,on);
}
void Link::check_in() { set(presence,true); }
bool Link::online(int member) const { return held(connection,member); }
bool Link::checked(int member) const { return held(presence,member); }
}
