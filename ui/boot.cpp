#include "boot.h"
#include "corvo.h"
#include <lvgl.h>
#include <algorithm>
#include <cmath>

namespace sentinel {
namespace {
constexpr int w=240, h=320;
constexpr unsigned night=0x06131f, jade=0x66f4c2, amber=0xffbf58;
alignas(64) uint32_t sky[h*w];

lv_obj_t *canvas, *title, *subtitle;

void rect(int x,int y,int width,int height,unsigned rgb) {
  int left=std::max(0,x), right=std::min(w,x+width);
  if(left>=right) return;
  for(int j=std::max(0,y);j<std::min(h,y+height);++j)
    std::fill(sky+j*w+left,sky+j*w+right,0xff000000|rgb);
}
float phase(int ms,int start,int duration) {
  float t=std::clamp((ms-start)/float(duration),0.f,1.f);
  return t*t*(3-2*t);
}
lv_obj_t *caption(const char *s,const lv_font_t *font,int spacing,unsigned color) {
  auto *o=lv_label_create(lv_screen_active());
  lv_label_set_text(o,s);
  lv_obj_set_style_text_font(o,font,0);
  lv_obj_set_style_text_letter_space(o,spacing,0);
  lv_obj_set_style_text_color(o,lv_color_hex(color),0);
  return o;
}
void landscape(int ms) {
  for(int y=0;y<h;y+=4) {
    int light=std::max(0,64-std::abs(215-y)/3);
    rect(0,y,w,4,night+light*0x101);
  }
  for(int i=0;i<46;++i) {
    int x=(i*73+13)%w, y=(i*i*13+17*i+5)%146;
    bool shine=(ms+i*123)%2100<220;
    rect(x,y,2,2,shine?amber:0x49808a);
    if(shine) { rect(x-2,y,6,1,amber); rect(x,y-2,1,6,amber); }
  }
  for(int layer=0;layer<3;++layer) {
    constexpr unsigned rocks[]={0x145361,0x0a3443,night};
    for(int x=0;x<w;x+=2) {
      int u=x+int(phase(ms,0,2200)*(3-layer)*16);
      int y=132+layer*24+std::min(x,w-x)/3+
            int(10*std::sin(u*.064+layer)+5*std::sin(u*.17));
      rect(x,y,2,h-y,rocks[layer]);
      if(layer==2 && x%12==0) {
        int size=4+(x*13)%9;
        for(int j=0;j<size;++j) {
          int r=j/2+j%3;
          rect(x-r,y-size*2+j*2,r*2+2,2,night);
        }
      }
    }
  }
}
}

void brand_icon(int x,int y) {
  // The dashboard and the opening never share a frame.
  constexpr int height=108;
  for(int j=0;j<height;++j) {
    const int light=j/4;
    rect(0,j,w,1,night+light*0x201);
  }
  for(int i=0;i<30;++i) {
    rect(8+(i*43)%228,3+(i*73)%81,1,1,0x53958c);
  }
  constexpr unsigned ridges[]={0x185565,0x103949,0x09222f};
  for(int layer=0;layer<3;++layer) {
    for(int i=0;i<w;i+=2) {
      int u=i+layer*54;
      int top=76+layer*12+int(10*std::sin(u*.054)+4*std::sin(u*.16));
      rect(i,top,2,height-top,ridges[layer]);
      if(layer==2 && i%14==0) {
        const int size=4+(i*7)%8;
        for(int j=0;j<size;j++) {
          int r=j/2+j%2;
          rect(i-r,top-size*2+2*j,2*r+2,2,ridges[layer]);
        }
      }
    }
  }
  for(int j=0;j<27;++j) for(int i=0;i<36;++i) {
    unsigned c=brand::corvo[j*2+1][i*2+1];
    if(!c) c=brand::corvo[j*2][i*2+1];
    if(!c) c=brand::corvo[j*2+1][i*2];
    if(c) rect(x+i,y+j,1,1,c);
  }
  auto *o=lv_canvas_create(lv_screen_active());
  lv_canvas_set_buffer(o,sky,w,height,LV_COLOR_FORMAT_XRGB8888);
  lv_obj_set_pos(o,0,0);
}

void boot_start() {
  auto *root=lv_screen_active();
  lv_obj_clean(root);
  lv_obj_remove_flag(root,LV_OBJ_FLAG_SCROLLABLE);
  canvas=lv_canvas_create(root);
  lv_canvas_set_buffer(canvas,sky,w,h,LV_COLOR_FORMAT_XRGB8888);
  title=caption("SENTINEL",&lv_font_montserrat_26,4,0xe9fff9);
  subtitle=caption("H I G H B O Y",&lv_font_montserrat_12,1,jade);
  boot_frame(0);
}

void boot_frame(uint32_t elapsed) {
  const int ms=elapsed;
  landscape(ms);
  for(int i=0;i<3;++i) {
    float p=phase(ms,150+i*360,1750);
    if(p<=0 || p>=1) continue;
    for(int a=0;a<360;a+=2) {
      float rad=a*.017453293f;
      rect(119+int(std::cos(rad)*p*136),119+int(std::sin(rad)*p*136),
           2,2,p<.65f?0x359d98:0x1a535f);
    }
  }
  const float sweep=phase(ms,230,1160);
  const int edge=int(121*sweep);
  const float eyes=phase(ms,1250,220)-phase(ms,2400,90)+phase(ms,2490,130);
  for(int y=0;y<54;++y) for(int x=0;x<72;++x) {
    unsigned c=brand::corvo[y][x];
    int depth=edge-x-y;
    if(!c || depth<0) continue;
    if(c==brand::red || c==brand::glint || c==brand::shadow) {
      if(std::abs(2*y-45)>eyes*10) c=brand::black;
    } else if(depth<3 && sweep<1) {
      c=jade;
    }
    rect(48+2*x,65+2*y,2,2,c);
  }
  float reveal=phase(ms,1500,520);
  lv_obj_align(title,LV_ALIGN_TOP_MID,2,207+int(12*(1-reveal)));
  lv_obj_set_style_opa(title,int(255*reveal),0);
  lv_obj_align(subtitle,LV_ALIGN_TOP_MID,0,248);
  lv_obj_set_style_opa(subtitle,int(255*phase(ms,2000,400)),0);
  int bars=int(phase(ms,0,boot_ms-300)*18);
  for(int i=0;i<18;++i) rect(67+6*i,289,4,3,i<bars?jade:0x233d49);
  lv_obj_invalidate(canvas);
}
}
