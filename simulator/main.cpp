#include "boot.h"
#include "display.h"
#include <SDL.h>
#include <lvgl.h>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace {
constexpr int width=240,height=320;
alignas(64) unsigned char pixels[width*height*4];
SDL_Renderer *renderer;
SDL_Texture *texture;
void present() {
  SDL_RenderClear(renderer);
  SDL_RenderCopy(renderer,texture,nullptr,nullptr);
  SDL_RenderPresent(renderer);
}
void flush(lv_display_t *display,const lv_area_t *,uint8_t *data) {
  SDL_UpdateTexture(texture,nullptr,data,width*4);
  present();
  lv_display_flush_ready(display);
}
int fail() {
  std::fprintf(stderr,"SDL: %s\n",SDL_GetError());
  SDL_Quit();
  return 1;
}
}
int main(int argc,char **argv) try {
  const bool test=argc>1 && std::string(argv[1])=="--test";
  if(SDL_Init(SDL_INIT_VIDEO)!=0) return fail();
  auto *window=SDL_CreateWindow("Sentinel | Chat | B: abertura   Tab: aparelho   L: link   1-3: escala",
      SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,width*2,height*2,
      test?SDL_WINDOW_HIDDEN:SDL_WINDOW_RESIZABLE);
  if(!window) return fail();
  renderer=SDL_CreateRenderer(window,-1,0);
  if(!renderer || SDL_RenderSetLogicalSize(renderer,width,height)!=0) return fail();
  texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_XRGB8888,SDL_TEXTUREACCESS_STREAMING,width,height);
  if(!texture) return fail();
  lv_init();
  lv_tick_set_cb(SDL_GetTicks);
  auto *display=lv_display_create(width,height);
  if(!display) return 1;
  lv_display_set_buffers(display,pixels,nullptr,sizeof pixels,LV_DISPLAY_RENDER_MODE_FULL);
  lv_display_set_flush_cb(display,flush);
  std::string path=":memory:";
  if(!test) {
    char *dir=SDL_GetPrefPath("Sentinel","Simulator");
    if(!dir) return fail();
    path=std::string(dir)+"history.sqlite3";
    SDL_free(dir);
  }
  sentinel::init_font();
  SDL_StopTextInput();
  sentinel::Team team(path.c_str());
  auto refresh=[&] {
    sentinel::draw(team);
    lv_refr_now(display);
    const auto before=team.unread;
    team.mark_visible();
    if(team.unread!=before) {
      sentinel::draw(team);
      lv_refr_now(display);
    }
  };
  bool booting=true;
  uint32_t start=SDL_GetTicks();
  sentinel::boot_start();
  auto snapshot=[](const std::string &name) {
    const auto *dir=SDL_getenv("SENTINEL_PREVIEW");
    if(!dir) return true;
    const auto file=std::string(dir)+"/"+name+".bmp";
    auto *shot=SDL_CreateRGBSurfaceWithFormatFrom(pixels,width,height,32,width*4,SDL_PIXELFORMAT_XRGB8888);
    if(!shot) return false;
    bool saved=SDL_SaveBMP(shot,file.c_str())==0;
    SDL_FreeSurface(shot);
    return saved;
  };
  if(test) {
    for(unsigned ms=0;ms<sentinel::boot_ms;ms+=50) {
      sentinel::boot_frame(ms);
      lv_refr_now(display);
      if(!snapshot("frame-"+std::to_string(ms))) return fail();
    }
    refresh();
    if(!snapshot("team")) return fail();
    team.confirm();
    team.navigate(1);
    team.move(1);
    refresh();
    if(!snapshot("contacts")) return fail();
    team.confirm();
    team.confirm();
    team.append("Olá, você está a caminho?");
    refresh();
    if(!snapshot("keyboard")) return fail();
    team.send();
    team.switch_member();
    team.move(1);
    team.confirm();
    refresh();
    team.confirm();
    team.append("Sim, chego em 10 minutos!");
    team.send();
    team.notice.clear();
    refresh();
    if(!snapshot("direct")) return fail();
    team.compose();
    team.append(std::string(120,'W'));
    team.send();
    team.move(-1);
    team.confirm();
    refresh();
    if(!snapshot("long")) return fail();
    team.back();
    team.back();
    for(int i=0;i<90;i++) {
      team.navigate(1);
      team.switch_member();
      refresh();
      if(i<4 && !snapshot("page"+std::to_string(i))) return fail();
    }
  }
  bool running=!test;
  uint32_t notice_start=0;
  while(running) {
    if(!team.notice.empty() && SDL_GetTicks()-notice_start>=1600) {
      team.notice.clear();
      if(!booting) refresh();
    }
    if(booting) {
      uint32_t elapsed=SDL_GetTicks()-start;
      if(elapsed>=sentinel::boot_ms) {
        booting=false;
        refresh();
      } else {
        sentinel::boot_frame(elapsed);
        lv_refr_now(display);
      }
    }
    SDL_Event event;
    if(!SDL_WaitEventTimeout(&event,25)) { lv_timer_handler(); continue; }
    if(event.type==SDL_QUIT) break;
    if(event.type==SDL_WINDOWEVENT) present();
    const bool typing=team.view==sentinel::View::keyboard;
    if(event.type==SDL_TEXTINPUT && typing && !booting) {
      team.append(event.text.text);
      notice_start=SDL_GetTicks();
      refresh();
      continue;
    }
    if(event.type!=SDL_KEYDOWN) continue;
    if(event.key.repeat && event.key.keysym.sym!=SDLK_UP && event.key.keysym.sym!=SDLK_DOWN) continue;
    const auto key=event.key.keysym.sym;
    if(typing) {
      switch(key) {
        case SDLK_LEFT: team.navigate(-1); break;
        case SDLK_RIGHT: team.navigate(1); break;
        case SDLK_UP: team.move(-1); break;
        case SDLK_DOWN: team.move(1); break;
        case SDLK_BACKSPACE: team.erase(); break;
        case SDLK_ESCAPE: team.back(); break;
        case SDLK_KP_ENTER: case SDLK_RETURN:
          if(event.key.keysym.mod & KMOD_CTRL) team.send();
          else team.confirm();
          break;
        default: continue;
      }
      if(team.view!=sentinel::View::keyboard) SDL_StopTextInput();
      notice_start=SDL_GetTicks();
      refresh();
      continue;
    }
    if(key==SDLK_b) {
      start=SDL_GetTicks();
      booting=true;
      sentinel::boot_start();
      continue;
    }
    if(booting && (key==SDLK_RETURN || key==SDLK_SPACE)) {
      booting=false;
      refresh();
      continue;
    }
    if(booting && key!=SDLK_ESCAPE && (key<SDLK_1 || key>SDLK_3)) continue;
    switch(key) {
      case SDLK_LEFT: team.navigate(-1); break;
      case SDLK_RIGHT: team.navigate(1); break;
      case SDLK_UP: team.move(-1); break;
      case SDLK_DOWN: team.move(1); break;
      case SDLK_TAB: team.switch_member(); break;
      case SDLK_l: team.toggle_link(); break;
      case SDLK_RETURN: case SDLK_SPACE: team.confirm(); break;
      case SDLK_BACKSPACE: team.back(); break;
      case SDLK_ESCAPE:
        if(team.view!=sentinel::View::list) team.back();
        else running=false;
        break;
      case SDLK_1: case SDLK_2: case SDLK_3:
        SDL_SetWindowSize(window,width*(key-SDLK_0),height*(key-SDLK_0)); break;
      default: continue;
    }
    if(team.view==sentinel::View::keyboard) SDL_StartTextInput();
    notice_start=SDL_GetTicks();
    if(!booting) refresh();
  }
  sentinel::close_font();
  lv_deinit();
  SDL_DestroyTexture(texture);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();
}
catch(const std::exception &error) {
  std::fprintf(stderr,"Sentinel: %s\n",error.what());
  SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Sentinel - Erro no histórico",error.what(),nullptr);
  SDL_Quit();
  return 1;
}
