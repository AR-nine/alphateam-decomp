#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
namespace hal {
enum Button { South,East,West,North,Back,Start,LB,RB,LStick,RStick,Up,Down,Left,Right,ButtonCount };
struct Pad {
    float lx=0,ly=0,rx=0,ry=0,lt=0,rt=0;
    unsigned pressed=0,down=0;
    bool hit(Button b) const {return pressed & (1u<<b);}
    bool held(Button b) const {return down & (1u<<b);}
    bool active() const {return pressed || down || lx || ly || rx || ry || lt || rt;}
};
inline float axis(int value,int dead){
    float v=std::clamp((std::abs(float(value))-dead)/(32767-dead),0.f,1.f);
    return value<0?-v:v;
}
struct RawMap {
    std::array<int,6> axes{0,1,2,3,4,5};
    std::array<int,ButtonCount> buttons{0,1,2,3,6,7,4,5,8,9,11,12,13,14};
    int dead=6500;
    template<size_t N> static void parse(const char* s,std::array<int,N>& mapping){
        if(!s) return;
        for(int& slot:mapping){
            char* end=nullptr;
            long value=std::strtol(s,&end,10);
            if(end==s || value< -1 || value>255 || (*end && *end!=',')) return;
            slot=int(value);
            if(!*end) break;
            s=end+1;
        }
    }
    RawMap(){
        parse(std::getenv("ALPHA_JOY_AXES"),axes);
        parse(std::getenv("ALPHA_JOY_BUTTONS"),buttons);
        if(auto s=std::getenv("ALPHA_DEADZONE")) dead=int(std::clamp(std::strtol(s,nullptr,10),0L,30000L));
    }
};
}
