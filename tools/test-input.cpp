#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "hal/host.hpp"
#include <cstdio>
int main(){

    auto host=hal::desktop("input test");
    host->poll();
    SDL_Event event{};
    event.type=SDL_KEYDOWN;
    event.key.keysym.sym=SDLK_SPACE;
    if(SDL_PushEvent(&event)!=1) return 1;
    event.type=SDL_KEYUP;
    if(SDL_PushEvent(&event)!=1 || !host->poll().activate || host->poll().activate) return 2;
    event.type=SDL_KEYDOWN;
    event.key.keysym.sym=SDLK_PAGEUP;
    if(SDL_PushEvent(&event)!=1 || host->poll().page!=-1) return 6;
    event.key.keysym.sym=SDLK_PAGEDOWN;
    if(SDL_PushEvent(&event)!=1 || host->poll().page!=1) return 7;
    event.key.keysym.sym=SDLK_ESCAPE;
    if(SDL_PushEvent(&event)!=1 || !host->poll().menu) return 3;
    event={};
    event.type=SDL_MOUSEBUTTONDOWN;
    event.button.button=SDL_BUTTON_LEFT;
    event.button.x=576;
    event.button.y=360;
    if(SDL_PushEvent(&event)!=1) return 4;
    auto click=host->poll();
    if(!click.click || click.x!=0 || click.y!=0) return 5;
    event.button.button=SDL_BUTTON_RIGHT;
    if(SDL_PushEvent(&event)!=1 || host->poll().remove) return 13;
    event.type=SDL_MOUSEBUTTONUP;
    if(SDL_PushEvent(&event)!=1 || !host->poll().remove) return 8;
    event={};
    event.type=SDL_KEYDOWN;
    event.key.keysym.sym=SDLK_3;
    if(SDL_PushEvent(&event)!=1 || host->poll().slot!=3) return 9;
    event.key.keysym.sym=SDLK_q;
    if(SDL_PushEvent(&event)!=1 || host->poll().turn!=-1) return 10;
    event.key.keysym.sym=SDLK_TAB;
    if(SDL_PushEvent(&event)!=1 || host->poll().cycle!=1) return 11;
    event.key.keysym.sym=SDLK_m;
    if(SDL_PushEvent(&event)!=1 || !host->poll().mute) return 12;
    std::puts("SDL event test PASS: Space down/up between frames, Escape menu, music toggle, center click");
}
