#pragma once
#include <array>
namespace hal {
enum Option { Resolution, Mode, Vsync, Msaa, Fog, Shadows, Particles, Scale,
              Music, Sfx, Movie, Dead, Stick, Mouse, InvertX, InvertY, ShowFps, FrameLimit, OptionCount };
struct Options {
    using Values=std::array<int,OptionCount>;
    Values v{0,0,1,0,100,1,1,100,100,100,100,20,100,100,0,0,0,4};
    static constexpr Values low{0,0,0,0,50,0,0,70,0,0,0,5,25,25,0,0,0,0};
    static constexpr Values high{3,2,1,3,200,1,1,100,100,100,100,40,200,200,1,1,1,6};
    static constexpr int rates[]={20,24,30,40,60,90,0};
    int fps() const {return rates[v[FrameLimit]];}
    static constexpr int widths[]={1152,1280,1600,1920}, heights[]={720,800,1000,1080};
    std::array<int,19> bindings{};
    bool valid() const {
        for(int i=0;i<OptionCount;++i) if(v[i]<low[i] || v[i]>high[i]) return false;
        for(int b:bindings) if(b<0 || (b>511 && (b<520 || (b>=534 && b<550) || b>561))) return false;
        return true;
    }
};
}
