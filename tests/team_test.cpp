#include "team.h"
#include <cassert>
#include <cstdio>
#include <unistd.h>
using namespace sentinel;

int main() {
  char file[]="/tmp/sentinel-test-XXXXXX";
  int fd=mkstemp(file);
  if(fd<0) return 1;
  close(fd);
  {
    Team t(file);
    t.confirm();
    t.switch_member();
    t.toggle_link();
    t.confirm();
    assert(!t.members[1].checked);
    t.switch_member();
    t.navigate(1);
    t.confirm();
    for(int i=0;i<25;i++) {
      t.compose();
      t.append("Aguardando");
      t.send();
    }
    assert(t.total==26 && t.notice=="Na fila: 1 de 3" && t.queued==25);
    assert(t.chat[0].receipt[1]==0 && t.chat[0].receipt[3]==-1);
    t.switch_member();
    t.mark_visible();
    assert(t.unread==26);
    t.confirm();
    t.mark_visible();
    assert(t.unread==23);
    for(int i=0;i<30;i++) t.move(-1);
    assert(t.offset==25 && t.chat[1].body=="Check-in");
    t.toggle_link();
    t.mark_visible();
    assert(t.unread==21);
    assert(t.history.fetch(0,group,25)[0].receipt[3]==-1);
    t.toggle_link();
    assert(t.history.fetch(0,group,25)[0].receipt[3]>0);
    t.switch_member();
    t.move(1);
    t.confirm();
    t.confirm();
    for(int l=0;l<4;l++) {
      t.layout=l;
      for(int i=0;i<30;i++) assert(!t.letter(i).empty());
    }
    t.layout=0;
    t.confirm();
    assert(t.draft()=="q");
    t.erase();
    t.append("Olá!");
    t.erase();
    assert(t.draft()=="Olá");
    t.send();
    assert(t.chat[0].sender==0 && t.chat[0].receipt[1]==0);
    t.compose();
    t.append("rascunho");
    t.switch_member();
    t.toggle_link();
    t.move(1);
    t.confirm();
    assert(t.total==1 && t.chat[0].body=="Olá");
    for(int i=0;i<30;i++) t.poll();
    assert(t.history.count(1,group)==26);
    t.confirm();
    assert(t.draft().empty());
    t.append("Olá, Corvo!");
    t.send();
    assert(t.total==2 && t.chat[0].receipt[0]==-1);
    t.switch_member();
    assert(t.history.count(2,0)==0 && t.history.count(2,1)==0);
  }
  {
    Team t(file);
    assert(t.unread==26 && t.badges[1]==1);
    t.navigate(1);
    t.move(1);
    t.confirm();
    assert(t.total==2 && t.chat[0].body=="Olá, Corvo!");
    t.mark_visible();
    assert(t.unread==25 && t.history.fetch(1,0,0)[0].receipt[0]>0);
    t.compose();
    t.append(std::string(119,'x')+"á");
    assert(t.draft().size()==119);
    t.erase();
    t.append("á");
    assert(t.draft().size()==120);
    t.send();
    t.switch_member();
    t.move(1);
    t.confirm();
    t.mark_visible();
    assert(t.badges[1]==1);
    t.move(-1);
    t.confirm();
    t.mark_visible();
    assert(t.badges[1]==0);
  }
  std::remove(file);
}
