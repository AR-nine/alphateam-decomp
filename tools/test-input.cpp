#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "hal/host.hpp"
#include <cstdio>
int main(){

    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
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
#if SDL_VERSION_ATLEAST(2,0,14)
    for(auto type:{SDL_JOYSTICK_TYPE_GAMECONTROLLER,SDL_JOYSTICK_TYPE_FLIGHT_STICK}){
        int index=SDL_JoystickAttachVirtual(type,6,16,1);
        bool mapped=type==SDL_JOYSTICK_TYPE_GAMECONTROLLER;
        if(index<0 || bool(SDL_IsGameController(index))!=mapped) return 14;
        auto joy=SDL_JoystickOpen(index);
        if(!joy) return 15;
        host->poll();
        hal::RawMap mapping;
        int axis=mapped?0:mapping.axes[0],button=mapped?0:mapping.buttons[0];
        SDL_JoystickSetVirtualAxis(joy,axis,32000);
        SDL_JoystickSetVirtualButton(joy,button,1);
        SDL_JoystickUpdate();
        auto input=host->poll();
        if(!input.usingPad || input.pad.lx<.9f || !input.pad.hit(hal::South)) return 16;
        if(host->poll().pad.hit(hal::South)) return 17;
        SDL_JoystickSetVirtualButton(joy,button,0);
        SDL_JoystickSetVirtualAxis(joy,axis,100);
        if(!mapped) SDL_JoystickSetVirtualHat(joy,0,SDL_HAT_UP);
        SDL_JoystickUpdate();
        auto neutral=host->poll();
        if(neutral.pad.lx || (!mapped && !neutral.pad.hit(hal::Up))) return 18;
        SDL_JoystickSetVirtualButton(joy,button,1);
        SDL_JoystickUpdate();
        SDL_JoystickSetVirtualButton(joy,button,0);
        SDL_JoystickUpdate();
        if(!host->poll().pad.hit(hal::South)) return 21;
        if(SDL_PushEvent(&event)!=1 || host->poll().usingPad) return 22;
        SDL_JoystickClose(joy);
        if(SDL_JoystickDetachVirtual(index)) return 19;
        host->poll();
        if(SDL_PushEvent(&event)!=1 || host->poll().usingPad) return 20;
        std::printf("Virtual device passed: %s\n",mapped?"GameController":"raw Joystick");
    }
#endif
    std::puts("SDL event test PASS: Space down/up between frames, Escape menu, music toggle, center click");
}
