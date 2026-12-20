#include "team.h"
#include <cassert>
#include <filesystem>
#include <stdexcept>
#include <unistd.h>

using namespace sentinel;

static void open_chat(Team &t,int index) {
  t.navigate(1);
  t.move(index);
  t.confirm();
}

static void send(Team &t,const std::string &body) {
  t.compose();
  t.append(body);
  t.send();
}

int main() {
  char dir[]="/tmp/sentinel-link-XXXXXX";
  if(!mkdtemp(dir)) return 1;
  {
    Team a(dir,0);
    assert(!a.members[1].online);
    {
      Team b(dir,1);
      bool rejected=false;
      try { Team duplicate(dir,1); }
      catch(const std::runtime_error &) { rejected=true; }
      assert(rejected);
      a.poll();
      assert(a.members[1].online && b.members[0].online && !b.members[2].online);
      b.switch_member();
      assert(b.active==1);
      a.confirm();
      b.poll();
      assert(b.members[0].checked && b.unread==1);
      open_chat(a,1);
      open_chat(b,1);
      send(a,"Olá, ALFA");
      b.poll();
      assert(b.total==1 && b.chat[0].body=="Olá, ALFA");
      b.mark_visible();
      a.poll();
      assert(a.chat[0].receipt[1]>0 && b.unread==1);
      b.compose();
      b.append("Resposta");
      send(a,"Outra mensagem");
      b.poll();
      assert(b.draft()=="Resposta" && b.view==View::keyboard);
      b.send();
      a.poll();
      assert(a.chat[0].body=="Resposta");
      a.move(-1);
      a.confirm();
      const auto pinned=a.chat[0].id;
      send(b,"Mais uma");
      a.poll();
      assert(a.view==View::details && a.chat.at(a.offset%visible).id==pinned);
      a.back();
      send(a,"Recebida antes de perder o link");
      b.toggle_link();
      b.poll();
      b.mark_visible();
      a.poll();
      assert(!a.members[1].online && a.chat[0].receipt[1]==-1);
      send(a,"Entrega após reconexão");
      assert(a.chat[0].receipt[1]==0 && a.queued==1);
      b.toggle_link();
      a.poll();
      assert(a.chat[1].receipt[1]>0);
      b.poll();
      assert(b.total==6 && a.total==6 && a.queued==0);
    }
    a.poll();
    assert(!a.members[1].online);
    Team c(dir,2);
    assert(c.unread==0 && c.history.count(2,0)==0);
    Team again(dir,1);
    assert(again.history.count(1,0)==6 && again.history.count(1,group)==1);
  }
  for(auto file:{"devices.lock","link.sqlite3","CORVO.sqlite3","ALFA.sqlite3","BRAVO.sqlite3","ECO.sqlite3"})
    std::filesystem::remove(std::filesystem::path(dir)/file);
  std::filesystem::remove(dir);
}
