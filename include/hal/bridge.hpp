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
    std::string owner;
    std::vector<DeviceState> history;
    Pad merge(const std::vector<DeviceState>& devices,unsigned taps){
        // A resting wheel or an uncalibrated legacy axis can report full
        // deflection forever. Route analog input from the last active device.
        unsigned down=0;
        int priority=0;
        auto changed=[](float a,float b){return std::abs(a-b)>.03f;};
        for(auto& d:devices){
            auto old=std::find_if(history.begin(),history.end(),[&](auto& x){return x.name==d.name;});
            auto& p=d.state;
            down|=p.down;
            Pad q=old==history.end()?Pad{}:old->state;
            bool motion=changed(p.lx,q.lx)||changed(p.ly,q.ly)||changed(p.rx,q.rx)||
                        changed(p.ry,q.ry)||changed(p.lt,q.lt)||changed(p.rt,q.rt);
            // Some WinMM drivers initialize every unused axis at its minimum.
            if(old==history.end() && d.name.find("WinMM")==0) motion=false;
            int rank=(p.down&~q.down)?3:motion?2:owner==d.name?1:0;
            if(rank>priority){priority=rank;owner=d.name;}
        }
        history=devices;
        Pad p;
        for(auto& d:devices) if(d.name==owner) p=d.state;
        p.down=down;
        p.pressed=(p.down|taps)&~previous;
        previous=p.down;
        return p;
    }
};
}
