#include "team.h"
#include <cassert>
#include <filesystem>
#include <unistd.h>
using namespace sentinel;

static void send(Team &t,const std::string &body) {
  t.compose();
  t.append(body);
  t.send();
}

int main() {
  {
    History h(":memory:");
    Channel channel{500,100};
    const auto id=h.send(0,"delayed",2,1,true);
    assert(h.drain(3,channel,1000));
    assert(!h.drain(3,channel,1499));
    assert(h.drain(3,channel,1500));
    assert(h.count(1,0)==0 && h.fetch(0,1,0).front().retries[1]==1);
    assert(!h.drain(3,channel,2999));
    assert(h.drain(3,channel,3000));
    assert(h.fetch(0,1,0).front().retries[1]==2);
    channel.loss_percent=0;
    assert(!h.drain(3,channel,5499));
    assert(!h.drain(1,channel,5500));
    assert(!h.drain(2,channel,5501));
    assert(h.drain(3,channel,5502));
    assert(!h.drain(3,channel,7000));
    assert(h.count(1,0)==1 && h.pending(0,id)==0);
  }
  {
    Team t;
    t.navigate(-1);
    t.move(1);
    t.move(1);
    t.confirm();
    assert(t.channel.latency_ms==250);
    t.move(1);
    for(int i=0;i<5;i++) t.confirm();
    assert(t.channel.loss_percent==100);
    t.confirm();
    assert(t.channel.loss_percent==0);
    t.navigate(1);
    t.navigate(1);
    t.move(1);
    t.confirm();
    t.toggle_link();
    send(t,"offline");
    assert(t.queued==1 && t.draft().empty());
    t.toggle_link();
    assert(t.queued==1 && t.history.count(1,0)==0);
    t.poll(Team::now_ms()+500);
    assert(t.queued==0 && t.history.count(1,0)==1);
  }
  char dir[]="/tmp/sentinel-queue-XXXXXX";
  if(!mkdtemp(dir)) return 1;
  {
    Team b(dir,1);
    {
      Team a(dir,0);
      a.navigate(1);
      a.confirm();
      send(a,"group 1");
      send(a,"group 2");
      assert(a.queued==4 && b.history.count(1,group)==2);
      a.back();
      a.move(1);
      a.confirm();
      a.channel.loss_percent=100;
      send(a,"lost");
      assert(a.queued==5 && a.chat.front().retries[1]==1);
      assert(b.history.count(1,0)==0);
    }
    Team c(dir,2);
    Team a(dir,0);
    const auto later=Team::now_ms()+10000;
    for(int i=0;i<5;i++) a.poll(later+i);
    assert(a.queued==2);
    assert(b.history.count(1,0)==1 && b.history.count(1,group)==2);
    assert(c.history.count(2,group)==2 && c.history.count(2,0)==0);
    Team d(dir,3);
    a.poll();
    assert(d.history.count(3,group)==1);
    assert(d.history.fetch(3,group,0)[0].body=="group 1");
    a.poll();
    a.poll();
    assert(d.history.count(3,group)==2 && a.queued==0);
    b.navigate(1);
    b.move(1);
    b.confirm();
    b.mark_visible();
    assert(a.history.fetch(0,1,0)[0].receipt[1]>0);
  }
  for(auto file:{"devices.lock","link.sqlite3","CORVO.sqlite3","ALFA.sqlite3","BRAVO.sqlite3","ECO.sqlite3"})
    std::filesystem::remove(std::filesystem::path(dir)/file);
  std::filesystem::remove(dir);
}
