#pragma once
#include "pad.hpp"
#include <string>
#include <vector>
namespace hal {
struct DeviceState {std::string name;Pad state;};
inline unsigned xbuttons(unsigned bits){
    constexpr unsigned masks[]={4096,8192,16384,32768,32,16,256,512,64,128,1,2,4,8};
    unsigned out=0;
    for(int i=0;i<ButtonCount;++i) if(bits&masks[i]) out|=1u<<i;
    return out;
}
inline int signedRange(int v,int low,int high){
    return high<=low?0:int(std::clamp((double(v)-low)/(high-low),0.,1.)*65535)-32768;
}
inline unsigned pov(unsigned angle){
    if(angle>=36000) return 0;
    constexpr unsigned u=1<<Up,r=1<<Right,d=1<<Down,l=1<<Left;
    constexpr unsigned hats[]={u,u|r,r,r|d,d,d|l,l,l|u};
    return hats[((angle+2250)/4500)%8];
}
struct PadBridge {
    unsigned previous=0;
    Pad merge(const std::vector<DeviceState>& devices,unsigned taps){
        Pad p;
        auto strongest=[](float& a,float b){if(std::abs(b)>std::abs(a)) a=b;};
        for(auto& device:devices){
            auto& b=device.state;
            p.down|=b.down;
            strongest(p.lx,b.lx);strongest(p.ly,b.ly);strongest(p.rx,b.rx);
            strongest(p.ry,b.ry);strongest(p.lt,b.lt);strongest(p.rt,b.rt);
        }
        p.pressed=(p.down|taps)&~previous;
        previous=p.down;
        return p;
    }
};
}
