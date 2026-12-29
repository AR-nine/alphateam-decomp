#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "hal/host.hpp"
#include <cstdio>
int main(){
    auto disk=hal::mount("extracted_game");
    auto host=hal::desktop(hal::member(disk->read("Map.pac"),"160B.TGA"),"input test");
    host->poll();
    SDL_Event event{};
    event.type=SDL_KEYDOWN;
    event.key.keysym.sym=SDLK_SPACE;
    if(SDL_PushEvent(&event)!=1) return 1;
    event.type=SDL_KEYUP;
    if(SDL_PushEvent(&event)!=1 || !host->poll().activate || host->poll().activate) return 2;
    event.type=SDL_KEYDOWN;
    event.key.keysym.sym=SDLK_ESCAPE;
    if(SDL_PushEvent(&event)!=1 || !host->poll().quit) return 3;
    std::puts("SDL event test PASS: Space down/up between frames, Escape");
}
