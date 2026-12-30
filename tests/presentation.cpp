#include "engine/effects.hpp"
#include "engine/menu.hpp"
#include "hal/video.hpp"
#include <fstream>
#include <algorithm>
#include <stdexcept>
#include <cstring>

static void check(bool value){
    if(!value) throw std::runtime_error("Presentation regression");
}
int main(){
    using namespace engine;
    const char puz[]="PUZVER 1\r\nFOG .3 .2 .1 1.2\r\nBGCOLOR .9 .8 .7\r\nE0000;Env;\nFOG 0 0 0 0";
    Effects fx({reinterpret_cast<const uint8_t*>(puz),sizeof(puz)-1});
    check(fx.air.fog[3]==1.2f && fx.air.sky[2]==.7f);
    check(Effects({}).air.fog[3]==0);
    Panel panel;
    panel.show(Screen::Headquarters);
    hal::Input input{};
    input.vertical=-1;
    check(panel.pick(input,4)==-1 && panel.selected==3);
    input={};input.activate=true;
    check(panel.pick(input,4)==3);
    input={};input.click=true;input.x=-.75f;input.y=1-445.f/360;
    check(panel.pick(input,4)==1);
    panel.show(Screen::Settings);
    check(panel.buttons(true,true)!=panel.buttons(false,true) && !panel.selected);
    for(auto state:{Screen::Victory,Screen::Failure,Screen::Brief}){
        panel.show(state);
        check(panel.buttons(false,true).size()==3);
    }
    const char* path="synthetic-video.tmp";
    std::vector<uint8_t> bytes(30+5880+460800,0);
    auto set=[&](unsigned p,unsigned v){
        for(int i=0;i<4;++i) bytes[p+i]=uint8_t(v>>(i*8));
    };
    std::memcpy(bytes.data(),"ATV1",4);
    set(4,1);set(8,5880);set(12,0x20001);set(16,22050);set(20,88200);set(24,0x100004);
    std::fill(bytes.end()-460800,bytes.end(),128);
    bytes[5910]=16;bytes[5911]=235;
    auto save=[&](size_t n){std::ofstream(path,std::ios::binary).write(reinterpret_cast<char*>(bytes.data()),n);};
    save(bytes.size()-1);
    check(!hal::video(path));
    save(bytes.size());
    auto v=hal::video(path);
    hal::Image im{};
    check(v && v->audio().size==5898 && v->frame(0,im) && !v->frame(1,im));
    check(im.width==640 && im.height==480 && im.rgba[0]==0 && im.rgba[4]==255);
    v.reset();
    set(4,0xffffffffu);save(bytes.size());
    check(!hal::video(path));
    std::filesystem::remove(path);
}
