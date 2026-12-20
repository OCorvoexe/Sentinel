#include "display.h"
#include "boot.h"
#include <lvgl.h>
#include <ctime>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace sentinel {
namespace {
constexpr unsigned bg=0x06131f, panel=0x102835, mint=0x66f4c2, ink=0xecf8f8,
                   dim=0xa0b9c7, gold=0xffbf58, muted=0x27424e, selected=0x133c40;
const auto *small=&lv_font_montserrat_12;
const auto *body=&lv_font_montserrat_14;
const auto *heading=&lv_font_montserrat_16;

void box(int x,int y,int w,int h,unsigned color,int radius=6) {
  auto *o=lv_obj_create(lv_screen_active());
  lv_obj_remove_style_all(o);
  lv_obj_set_pos(o,x,y);
  lv_obj_set_size(o,w,h);
  lv_obj_set_style_radius(o,radius,0);
  lv_obj_set_style_bg_color(o,lv_color_hex(color),0);
  lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
}

void text(int x,int y,const std::string &s,unsigned color=ink,
          const lv_font_t *font=small,int width=0,lv_text_align_t align=LV_TEXT_ALIGN_LEFT) {
  auto *o=lv_label_create(lv_screen_active());
  lv_label_set_text(o,s.c_str());
  lv_obj_set_style_text_font(o,font,0);
  lv_obj_set_style_text_color(o,lv_color_hex(color),0);
  if(width) {
    lv_obj_set_width(o,width);
    lv_obj_set_style_text_align(o,align,0);
  }
  lv_obj_set_pos(o,x,y);
}

void header(const Team &t) {
  const auto &self=t.members[t.active];
  brand_icon(10,7);
  text(53,10,"SENTINEL",ink,heading);
  box(151,8,80,23,self.online?selected:0x443521,11);
  box(159,16,7,7,self.online?mint:gold);
  text(168,12,names[t.active],self.online?mint:gold,small,59,LV_TEXT_ALIGN_CENTER);
}

void dashboard(const Team &t) {
  int online=0, checked=0;
  for(const auto &m:t.members) {
    if(m.online) ++online;
    if(m.online && m.checked) ++checked;
  }
  const std::string values[]={std::to_string(online)+"/"+std::to_string(t.members.size()),
                              std::to_string(checked),std::to_string(online-checked)};
  const char *labels[]={"Online","Check-ins","Pendentes"};
  const unsigned colors[]={mint,ink,online==checked?mint:gold};
  for(int i=0;i<3;i++) {
    text(i*80,39,values[i],colors[i],&lv_font_montserrat_26,80,LV_TEXT_ALIGN_CENTER);
    text(i*80,72,labels[i],ink,small,80,LV_TEXT_ALIGN_CENTER);
  }
  for(unsigned i=0;i<t.members.size();++i) {
    const auto &m=t.members[i];
    box(11+55*i,99,52,3,!m.online?muted:m.checked?mint:gold,1);
  }
  text(11,113,"EQUIPE",dim);
  text(110,113,"GPS sem dados",dim,small,119,LV_TEXT_ALIGN_RIGHT);
  for(unsigned i=0;i<t.members.size();++i) {
    const auto &m=t.members[i];
    const int y=133+i*27;
    const bool active=static_cast<int>(i)==t.active;
    const unsigned accent=!m.online?dim:m.checked?mint:gold;
    if(active) {
      box(9,y,222,25,selected,5);
      box(9,y+4,3,17,mint,1);
    }
    if(m.online) {
      box(22,y+5,6,6,mint,3);
      box(19,y+12,12,7,mint,3);
    } else text(19,y+4,LV_SYMBOL_CLOSE,dim,body);
    text(40,y+4,names[i],m.online?ink:dim,body);
    if(active) text(104,y+5,"EU",mint);
    text(144,y+5,!m.online?"Sem link":m.checked?"Presente":"Pendente",accent);
    text(212,y+5,!m.online?LV_SYMBOL_MINUS:m.checked?LV_SYMBOL_OK:LV_SYMBOL_REFRESH,accent);
  }
}

lv_font_t *mono=nullptr;
std::vector<char> font_bytes;

std::string lines(const std::string &value,int columns,bool preview=false) {
  std::string out;
  std::vector<size_t> starts;
  for(size_t i=0;i<value.size();++i) {
    if((value[i]&192)!=128) starts.push_back(i);
  }
  starts.push_back(value.size());
  int count=int(starts.size())-1;
  int limit=preview?std::min(count,preview_chars):count;
  for(int first=0;first<limit;) {
    int last=std::min(first+columns,limit);
    if(last<limit && preview) {
      for(int split=last;split>=limit-preview_chars/2 && split>first;--split) {
        if(value[starts[split-1]]==' ' && split>=last/2) { last=split; break; }
      }
    }
    if(first) out+='\n';
    out+=value.substr(starts[first],starts[last]-starts[first]);
    first=last;
  }
  if(count>limit) out+="..";
  return out;
}

void keyboard(const Team &t) {
  text(10,42,"Para: "+t.title(),mint,body);
  text(131,43,std::to_string(t.draft().size())+"/120 B",dim,small,98,LV_TEXT_ALIGN_RIGHT);
  box(7,63,226,94,panel);
  text(14,68,lines(t.draft()+"|",26),ink,mono);
  if(t.view==View::quick) {
    for(int i=0;i<int(phrases.size());++i) {
      bool focus=t.selected==i;
      box(8,164+i*32,224,28,focus?mint:panel);
      text(19,169+i*32,phrases[i],focus?bg:ink,body);
    }
    text(11,297,"OK insere   /   Esc volta",dim);
    return;
  }
  for(int i=0;i<30;++i) {
    int x=6+(i%10)*23,y=163+(i/10)*27;
    box(x,y,21,24,i==t.key?mint:muted,4);
    text(x,y+4,t.letter(i),i==t.key?bg:ink,mono,21,LV_TEXT_ALIGN_CENTER);
  }
  const char *modes[]={"ABC","123","áéí","abc"};
  const char *actions[]={modes[t.layout],"Esp",LV_SYMBOL_BACKSPACE,"Frases","Enviar"};
  for(int i=0;i<5;++i) {
    bool focus=t.key==30+i;
    box(6+46*i,245,44,29,focus?mint:i==4?selected:panel,4);
    text(6+46*i,252,actions[i],focus?bg:i==4?mint:ink,i==0?mono:small,44,LV_TEXT_ALIGN_CENTER);
  }
  text(0,287,t.notice.empty()?"Ctrl+Enter envia   /   Esc volta":t.notice,
       t.notice.empty()?dim:gold,small,240,LV_TEXT_ALIGN_CENTER);
}

void contacts(const Team &t) {
  text(10,44,"Conversas",ink,heading);
  if(t.queued) text(10,74,"Entregas na fila: "+std::to_string(t.queued),gold);
  else text(10,74,"Grupo e mensagens diretas");
  for(int i=0;i<int(names.size());++i) {
    const int peer=t.peer(i),y=111+i*33;
    const bool focus=i==t.thread;
    box(10,y,220,30,focus?selected:panel);
    if(focus) box(10,y+5,3,20,mint,1);
    text(20,y+4,peer==group?"Grupo":names[peer],focus?mint:ink,body);
    std::string status=peer==group?"Equipe":t.members[peer].online?"Online":"Sem link";
    if(!t.members[t.active].drafts[i].empty()) status="Rascunho";
    text(110,y+7,status,dim,small,79,LV_TEXT_ALIGN_RIGHT);
    if(t.badges[i]) text(192,y+7,t.badges[i]>99?"99+":std::to_string(t.badges[i]),gold,small,31,LV_TEXT_ALIGN_CENTER);
  }
}

std::string stamp(int64_t value,const char *format) {
  std::time_t raw=value;
  auto *local=std::localtime(&raw);
  char out[32];
  return local && std::strftime(out,sizeof(out),format,local)?out:"--";
}

void details(const Team &t,const Message &m) {
  const bool mine=m.sender==t.active;
  text(11,43,mine?"Minha mensagem":names[m.sender],mint,heading);
  box(0,65,240,180,bg,0);
  text(10,67,stamp(m.sent,"%d/%m/%Y  %H:%M:%S"),dim);
  text(10,85,lines(m.body,26),ink,mono);
  if(!mine) {
    auto ack=m.receipt[t.active];
    text(10,182,t.thread?"Mensagem direta":"Mensagem do grupo",ink,body);
    text(10,205,ack>0?"Leitura confirmada":"Leitura aguarda link",ack>0?mint:gold);
    if(ack>0) text(10,224,stamp(ack,"%d/%m/%Y   %H:%M:%S"),dim);
    return;
  }
  int y=177;
  for(int i=0;i<int(names.size());++i) {
    if(i==m.sender || (t.thread && i!=t.peer(t.thread))) continue;
    const auto state=m.receipt[i];
    text(10,y,names[i],ink);
    if(m.retries[i]>=0) {
      const bool connected=t.members[i].online && t.members[t.active].online;
      std::string status=connected?"Na fila":"Aguarda link";
      if(m.retries[i]>0) status+=" ("+std::to_string(m.retries[i])+"x)";
      text(74,y,status,gold,small,156,LV_TEXT_ALIGN_RIGHT);
    } else text(74,y,state>0?"Lida "+stamp(state,"%d/%m %H:%M:%S"):state?"Entregue":"Sem entrega",
         state>0?mint:state?dim:gold,small,156,LV_TEXT_ALIGN_RIGHT);
    y+=22;
  }
}

void conversation(const Team &t) {
  if(t.view==View::details && !t.chat.empty()) {
    details(t,t.chat.at(t.offset%visible));
    return;
  }
  text(11,45,t.title(),ink,heading);
  if(t.chat.empty()) {
    text(0,136,LV_SYMBOL_ENVELOPE,mint,&lv_font_montserrat_26,240,LV_TEXT_ALIGN_CENTER);
    text(0,175,"Nenhuma mensagem",dim,body,240,LV_TEXT_ALIGN_CENTER);
    return;
  }
  text(79,47,std::to_string(t.total-std::max(t.offset,0))+" / "+std::to_string(t.total),ink,small,150,LV_TEXT_ALIGN_RIGHT);
  box(0,71,240,174,bg,0);
  for(int i=0;i<int(t.chat.size());++i) {
    const auto &m=t.chat[i];
    const bool mine=m.sender==t.active, focused=i==t.offset%visible;
    const int x=mine?28:9, y=187-i*56;
    box(x,y,203,52,mine?selected:panel,8);
    if(focused) box(mine?x+199:x,y+7,3,38,mint,1);
    text(x+10,y+4,mine?"EU":names[m.sender],mine?mint:gold);
    text(x+9,y+20,lines(m.body,preview_chars/2,true),ink,mono);
    text(x+113,y+4,stamp(m.sent,"%d/%m %H:%M"),dim,small,81,LV_TEXT_ALIGN_RIGHT);
    if(mine) {
      int read=0, delivered=0;
      for(auto value:m.receipt) {
        read+=value>0;
        delivered+=value!=0;
      }
      bool pending=false;
      for(auto value:m.retries) pending|=value>=0;
      if(pending) text(x+43,y+4,LV_SYMBOL_REFRESH,gold);
      else text(x+43,y+4,delivered?LV_SYMBOL_OK:LV_SYMBOL_WARNING,read?mint:gold);
      if(pending && !delivered) text(x+60,y+4,"Fila",gold);
      if(delivered) text(x+60,y+4,std::to_string(read)+"/"+std::to_string(delivered),read?mint:dim);
    }
  }
  if(t.chat.size()<3) text(12,78,LV_SYMBOL_UP " Selecione para ler",dim);
}

void extras(const Team &t) {
  if(t.page==Page::map) {
    text(12,45,"Mapa",ink,heading);
    text(0,123,LV_SYMBOL_GPS,dim,&lv_font_montserrat_26,240,LV_TEXT_ALIGN_CENTER);
    text(0,166,"Sem dados de GPS",ink,body,240,LV_TEXT_ALIGN_CENTER);
    text(0,190,"Nenhuma posição compartilhada",dim,mono,240,LV_TEXT_ALIGN_CENTER);
  } else if(t.page==Page::alerts) {
    text(12,45,"Alertas",ink,heading);
    text(12,75,"Sem ler: "+std::to_string(t.unread),gold);
    text(120,75,"Fila: "+std::to_string(t.queued),t.queued?gold:ink,small,107,LV_TEXT_ALIGN_RIGHT);
    for(int i=0;i<int(names.size());++i) {
      const auto &m=t.members[i];
      box(10,112+32*i,220,29,panel);
      text(17,119+32*i,names[i]);
      text(80,119+32*i,!m.online?"Sem link":m.checked?"Presente":"Falta check-in",
           m.checked?mint:gold,small,138,LV_TEXT_ALIGN_RIGHT);
    }
  } else {
    text(12,45,"Ajustes",ink,heading);
    text(12,76,"Entregas na fila: "+std::to_string(t.queued),t.queued?gold:dim);
    const char *labels[]={"Aparelho","Link","Latência","Perda"};
    const std::string values[]={names[t.active],t.members[t.active].online?"Ligado":"Desligado",
      std::to_string(t.channel.latency_ms)+" ms",std::to_string(t.channel.loss_percent)+"%"};
    for(int i=0;i<4;i++) {
      int y=111+i*33;
      const bool focus=t.selected==i;
      box(10,y,220,30,focus?selected:panel);
      if(focus) box(10,y+5,3,20,mint,1);
      text(19,y+6,labels[i],i==0 && t.link?dim:ink,i==2?mono:body);
      text(112,y+6,values[i],focus?mint:dim,body,106,LV_TEXT_ALIGN_RIGHT);
    }
  }
}

void footer(const Team &t) {
  const auto &self=t.members[t.active];
  const bool offline=!self.online && t.page==Page::team;
  const int page=int(t.page);
  const char *actions[]={self.checked?"Repetir check-in":"Fazer check-in","Abrir conversa",
                         "Voltar para equipe","Ir para o chat",t.selected>=2?"Alterar valor":t.selected?"Alternar link":"Trocar aparelho"};
  const char *action=actions[page];
  if(t.view==View::thread) action=t.offset<0?"Escrever":"Ver detalhes";
  if(t.view==View::details) action="Voltar ao chat";
  const auto accent=offline?gold:mint;
  if(!t.notice.empty()) {
    box(10,247,220,34,panel,7);
    text(10,255,t.notice,gold,small,220,LV_TEXT_ALIGN_CENTER);
  } else {
    box(10,247,220,34,accent,7);
    box(17,253,33,22,bg,5);
    text(17,257,offline?"L":"OK",accent,small,33,LV_TEXT_ALIGN_CENTER);
    text(53,255,offline?"Ativar link":action,bg,body,171,LV_TEXT_ALIGN_CENTER);
  }
  const char *tabs[]={"Equipe","Chat","Mapa","Alertas","Ajustes"};
  for(int i=0;i<int(Page::count);++i) {
    box(2+i*48,288,44,2,page==i?mint:muted,1);
    text(i*48,297,tabs[i],page==i?mint:dim,small,48,LV_TEXT_ALIGN_CENTER);
  }
  if(t.unread) box(87,294,5,5,gold);
}
}

void init_font() {
  std::ifstream font(SENTINEL_FONT,std::ios::binary);
  font_bytes.assign(std::istreambuf_iterator<char>(font),std::istreambuf_iterator<char>());
  if(font_bytes.empty()) throw std::runtime_error("DejaVu Sans Mono");
  mono=lv_tiny_ttf_create_data(font_bytes.data(),font_bytes.size(),14);
  if(!mono) throw std::runtime_error("TTF");
}
void close_font() {
  lv_obj_clean(lv_screen_active());
  lv_tiny_ttf_destroy(mono);
}

void draw(const Team &t) {
  auto *root=lv_screen_active();
  lv_obj_clean(root);
  lv_obj_remove_flag(root,LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(root,lv_color_hex(bg),0);
  header(t);
  if(t.view==View::keyboard || t.view==View::quick) {
    keyboard(t);
    return;
  }
  if(t.page==Page::team) dashboard(t);
  else if(t.page!=Page::chat) extras(t);
  else if(t.view==View::list) contacts(t);
  else conversation(t);
  footer(t);
}
}
