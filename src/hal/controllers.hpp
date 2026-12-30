#pragma once
#include "hal/pad.hpp"
#include <SDL.h>
#include <map>
namespace hal {
// SDL instance IDs survive device-index changes when a neighbour disconnects.
class Controllers {
    struct Device {
        SDL_GameController* mapped=nullptr;
        SDL_Joystick* raw=nullptr;
        unsigned previous=0,taps=0;
        void close(){
            if(mapped) SDL_GameControllerClose(mapped);
            else if(raw) SDL_JoystickClose(raw);
        }
    };
    std::map<SDL_JoystickID,Device> devices;
    RawMap map;
    static constexpr SDL_GameControllerButton codes[]={
            SDL_CONTROLLER_BUTTON_A,SDL_CONTROLLER_BUTTON_B,SDL_CONTROLLER_BUTTON_X,SDL_CONTROLLER_BUTTON_Y,
            SDL_CONTROLLER_BUTTON_BACK,SDL_CONTROLLER_BUTTON_START,
            SDL_CONTROLLER_BUTTON_LEFTSHOULDER,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
            SDL_CONTROLLER_BUTTON_LEFTSTICK,SDL_CONTROLLER_BUTTON_RIGHTSTICK,
            SDL_CONTROLLER_BUTTON_DPAD_UP,SDL_CONTROLLER_BUTTON_DPAD_DOWN,
            SDL_CONTROLLER_BUTTON_DPAD_LEFT,SDL_CONTROLLER_BUTTON_DPAD_RIGHT};
public:
    void add(int index){
        auto id=SDL_JoystickGetDeviceInstanceID(index);
        if(id<0 || devices.count(id)) return;
        Device d;
        if(SDL_IsGameController(index)) d.mapped=SDL_GameControllerOpen(index);
        d.raw=d.mapped?SDL_GameControllerGetJoystick(d.mapped):SDL_JoystickOpen(index);
        if(d.raw) devices.emplace(id,d);
    }
    void remove(SDL_JoystickID id){
        auto i=devices.find(id);
        if(i!=devices.end()){i->second.close();devices.erase(i);}
    }
    void clear(){while(!devices.empty()) remove(devices.begin()->first);}
    // Retain taps released between frames. Ignore duplicate joystick events
    // from mapped controllers.
    void press(SDL_JoystickID id,int button,bool mapped){
        auto it=devices.find(id);
        if(it==devices.end() || bool(it->second.mapped)!=mapped) return;
        for(int i=0;i<ButtonCount;++i)
            if((mapped?int(codes[i]):map.buttons[i])==button) it->second.taps|=1u<<i;
    }
    void deadzone(int n){map.dead=n;}
    int deadzone() const {return map.dead;}
    Pad sample(std::vector<DeviceState>& states){
        const auto native=states.size();
        size_t xbox=0;
        for(auto& state:states) xbox+=state.name.find("XInput")==0;
        size_t legacy=native-xbox;
        Pad out;
        for(auto& entry:devices){
            auto& d=entry.second;
            auto type=d.mapped?SDL_GameControllerGetType(d.mapped):SDL_CONTROLLER_TYPE_UNKNOWN;
            bool virtualDevice=SDL_JoystickGetVendor(d.raw)==0 && SDL_JoystickGetProduct(d.raw)==0;
            if(!virtualDevice && xbox && (type==SDL_CONTROLLER_TYPE_XBOX360 || type==SDL_CONTROLLER_TYPE_XBOXONE)){
                --xbox;d.taps=0;continue;
            }
            if(!virtualDevice && legacy && !d.mapped){--legacy;d.taps=0;continue;}
            auto read=[&](int i){
                int j=map.axes[i];
                int value=d.mapped?SDL_GameControllerGetAxis(d.mapped,SDL_GameControllerAxis(i)):
                    j>=0 && j<SDL_JoystickNumAxes(d.raw)?SDL_JoystickGetAxis(d.raw,j):0;
                return axis(value,map.dead);
            };
            auto merge=[](float& a,float b){if(std::abs(b)>std::abs(a)) a=b;};
            merge(out.lx,read(0));merge(out.ly,read(1));
            merge(out.rx,read(2));merge(out.ry,read(3));
            merge(out.lt,std::max(0.f,read(4)));merge(out.rt,std::max(0.f,read(5)));
            unsigned mask=0;
            for(int i=0;i<ButtonCount;++i){
                int j=map.buttons[i];
                if(d.mapped?SDL_GameControllerGetButton(d.mapped,codes[i]):
                   j>=0 && j<SDL_JoystickNumButtons(d.raw) && SDL_JoystickGetButton(d.raw,j))
                    mask|=1u<<i;
            }
            if(!d.mapped && SDL_JoystickNumHats(d.raw)){
                int hat=SDL_JoystickGetHat(d.raw,0);
                if(hat&SDL_HAT_UP) mask|=1u<<Up;
                if(hat&SDL_HAT_DOWN) mask|=1u<<Down;
                if(hat&SDL_HAT_LEFT) mask|=1u<<Left;
                if(hat&SDL_HAT_RIGHT) mask|=1u<<Right;
            }
            Pad state{read(0),read(1),read(2),read(3),std::max(0.f,read(4)),std::max(0.f,read(5))};
            state.down=mask;
            states.push_back({std::string(d.mapped?"SDL Controller #":"SDL Joystick #")+std::to_string(entry.first),state});
            out.down|=mask;
            out.pressed|=d.taps | (mask & ~d.previous);
            d.taps=0;
            d.previous=mask;
        }
        return out;
    }
};
}
