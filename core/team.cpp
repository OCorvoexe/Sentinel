#include "team.h"
#include <algorithm>
#include <chrono>

namespace sentinel {
namespace {
int wrap(int n,int count) { return (n+count)%count; }
const std::array<std::u32string,4> keys={
  U"qwertyuiopasdfghjklçzxcvbnm,.?",
  U"QWERTYUIOPASDFGHJKLÇZXCVBNM!?:",
  U"1234567890-+/@#%&*()=;:'_.,!?$",
  U"áàâãéêíóôõúüçÁÀÂÃÉÊÍÓÔÕÚÜ.,!?-"
};
}
Team::Team(const char *path):history(path) {
  for(unsigned i=0;i<members.size();++i) history.reconnect(i);
  load();
}
Team::Team(const std::string &directory,int device)
    :link(std::make_unique<Link>(directory,device)),
     history((directory+"/"+names.at(device)+".sqlite3").c_str()),active(device) {
  history.attach(directory,device);
  history.reconnect(active);
  link->connect(true);
  poll();
  load();
}

int64_t Team::now_ms() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

bool Team::poll(int64_t now) {
  bool changed=false;
  unsigned online=0;
  for(int i=0;i<int(names.size());++i) {
    auto &m=members[i];
    if(link && i!=active) {
      const bool connected=link->online(i);
      const bool checked=connected && link->checked(i);
      changed|=m.online!=connected || m.checked!=checked;
      m.online=connected;
      m.checked=checked;
    }
    if(m.online) online|=1u<<i;
  }
  const bool progressed=history.drain(online,channel,now);
  const auto version=history.version();
  if(!progressed && version==last_version) return changed;
  last_version=version;
  load(true);
  return true;
}

int Team::peer(int row) const {
  if(!row) return group;
  return row-1>=active ? row : row-1;
}
std::string Team::title() const { return thread?names[peer(thread)]:"Grupo"; }
std::string Team::letter(int index) const {
  auto c=keys.at(layout).at(index);
  if(c<128) return std::string(1,char(c));
  return {char(0xc0|(c>>6)),char(0x80|(c&63))};
}
void Team::load(bool keep_selection) {
  queued=history.pending(active);
  unread=0;
  for(int i=0;i<int(names.size());++i) {
    badges[i]=history.count(active,peer(i),true);
    unread+=badges[i];
  }
  const auto pinned=offset>=0 && !chat.empty() && (view==View::details || keep_selection) ?
                    chat.at(offset%visible).id : 0;
  chat.clear();
  if(view==View::list) return;
  total=history.count(active,peer(thread));
  if(pinned) offset=history.position(active,peer(thread),pinned);
  offset=std::clamp(offset,-1,total-1);
  chat=history.fetch(active,peer(thread),std::max(offset,0)/visible*visible);
}
void Team::mark_visible() {
  if((view!=View::thread && view!=View::details) || !badges[thread]) return;
  std::vector<Message> shown;
  if(view==View::details) shown.push_back(chat.at(offset%visible));
  else for(const auto &m:chat) {
    int chars=std::count_if(m.body.begin(),m.body.end(),[](unsigned char c){ return (c&192)!=128; });
    if(chars<=preview_chars) shown.push_back(m);
  }
  history.read(active,shown,members[active].online);
  load();
}
void Team::navigate(int delta) {
  notice.clear();
  if(view==View::keyboard) {
    int width=key>=30?5:10;
    key=key/width*width+wrap(key%width+delta,width);
    return;
  }
  if(view!=View::list) { back(); return; }
  selected=thread=0;
  page=static_cast<Page>(wrap(int(page)+delta,int(Page::count)));
  if(link && page==Page::settings) selected=1;
  load();
}
void Team::move(int delta) {
  notice.clear();
  if(view==View::keyboard) {
    int row=wrap(key/10+delta,4);
    key=row*10+(row==3?key%10/2:key>=30?key%5*2:key%10);
  } else if(view==View::thread) {
    offset-=delta;
    load();
  } else if(view==View::quick) selected=wrap(selected+delta,phrases.size());
  else if(view==View::list) {
    if(page==Page::chat) thread=wrap(thread+delta,names.size());
    if(page==Page::settings) {
      const int first=link?1:0;
      selected=first+wrap(selected-first+delta,4-first);
    }
  }
}
void Team::switch_member() {
  if(link) { notice="Aparelho fixo"; return; }
  active=(active+1)%members.size();
  thread=offset=selected=0;
  view=View::list;
  notice.clear();
  load();
}
void Team::toggle_link() {
  auto &self=members[active];
  if(!self.online) history.reconnect(active);
  if(link) link->connect(!self.online);
  self.online=!self.online;
  self.checked=false;
  notice=self.online?"Conectado":"Link desligado";
  poll();
  load();
}
void Team::compose() {
  if(page!=Page::chat) return;
  view=View::keyboard;
  layout=key=0;
  notice.clear();
}
void Team::append(const std::string &value) {
  if(view!=View::keyboard) return;
  notice.clear();
  for(size_t i=0;i<value.size();) {
    unsigned char c=value[i];
    int size=c<128?1:c<224?2:c<240?3:4;
    if(i+size>value.size()) break;
    if((c>=32 && c<127) || (c==195 && (value[i+1]&192)==128)) {
      if(draft().size()+size>max_bytes) { notice="Limite de 120 bytes"; return; }
      members[active].drafts[thread].append(value,i,size);
    } else notice="Caractere sem suporte";
    i+=size;
  }
}
void Team::erase() {
  auto &s=members[active].drafts[thread];
  notice.clear();
  if(s.empty()) return;
  size_t pos=s.size()-1;
  while(pos && (s[pos]&192)==128) --pos;
  s.erase(pos);
}
void Team::back() {
  notice.clear();
  if(view==View::quick) view=View::keyboard;
  else if(view==View::thread) view=View::list;
  else if(view!=View::list) view=View::thread;
  else { page=Page::team; selected=thread=0; }
  load();
}
void Team::confirm() {
  if(view==View::keyboard) {
    if(key<30) append(letter(key));
    else if(key==30) layout=wrap(layout+1,keys.size());
    else if(key==31) append(" ");
    else if(key==32) erase();
    else if(key==33) { selected=0; view=View::quick; }
    else send();
    return;
  }
  if(view==View::quick) {
    view=View::keyboard;
    append(phrases[selected]);
    key=34;
    return;
  }
  if(view==View::details) { back(); return; }
  if(view==View::thread) {
    if(offset<0) compose();
    else view=View::details;
    return;
  }
  switch(page) {
    case Page::chat: view=View::thread; offset=-1; load(); break;
    case Page::team: publish("Check-in",group,true); break;
    case Page::alerts: page=Page::chat; thread=0;
      for(int i=0;i<int(badges.size());++i) if(badges[i]) { thread=i; break; }
      break;
    case Page::settings: {
      constexpr std::array latency{0,250,500,1000,2000,5000};
      constexpr std::array loss{0,10,25,50,75,100};
      auto next=[](const auto &values,int current) {
        auto it=std::find(values.begin(),values.end(),current);
        return it==values.end() || ++it==values.end()?values.front():*it;
      };
      if(selected==0) switch_member();
      else if(selected==1) toggle_link();
      else if(selected==2) channel.latency_ms=next(latency,channel.latency_ms);
      else channel.loss_percent=next(loss,channel.loss_percent);
      break;
    }
    case Page::map: page=Page::team; break;
    default: break;
  }
}
void Team::send() {
  if(view!=View::keyboard) return;
  if(draft().find_first_not_of(' ')==std::string::npos) { notice="Digite uma mensagem"; return; }
  publish(draft(),peer(thread),false);
}
void Team::publish(const std::string &body,int target,bool check) {
  if(check && !members[active].online) { notice="Sem link. Use L"; return; }
  poll();
  unsigned recipients=0;
  int intended=0;
  for(int i=0;i<int(members.size());++i) {
    if(i==active || (check && !members[i].online) || (target!=group && i!=target)) continue;
    recipients|=1u<<i;
    ++intended;
  }
  const auto id=history.send(active,body,recipients,target,!check);
  if(check) {
    if(link) link->check_in();
    members[active].checked=true;
  }
  else {
    poll();
    members[active].drafts[thread].clear();
    view=View::thread;
    offset=-1;
  }
  const int waiting=history.pending(active,id);
  const int count=target==group?int(members.size())-1:1;
  notice=waiting ? "Na fila: "+std::to_string(waiting)+" de "+std::to_string(count)
                 : std::string(check?"Check-in":"Entrega")+"  "+
                   std::to_string(intended)+"/"+std::to_string(count);
  load();
}
}
