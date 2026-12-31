#include "engine/effects.hpp"
#include "engine/menu.hpp"
#include "hal/avi.hpp"
#include "hal/host.hpp"
#include "engine/frame_clock.hpp"
#include <sstream>
#include <fstream>
#include <algorithm>
#include <stdexcept>
#include <cstring>

static void check(bool value){
    if(!value) throw std::runtime_error("Presentation regression");
}
int main(){
    using namespace engine;
    for(int rate:hal::Options::rates){
        FrameClock clock;
        auto origin=FrameClock::Time{};
        clock.configure(rate,origin);
        if(!rate){clock.presented(origin);check(clock.next==origin);continue;}
        for(int frame=0;frame<rate;++frame) clock.presented(clock.next);
        check(std::abs(std::chrono::duration<double>(clock.next-origin).count()-1)<.00001);
        check(std::abs(int(clock.rate)-rate)<=2);
        clock.presented(origin+std::chrono::seconds(5));
        check(clock.next>=origin+std::chrono::seconds(5));
    }
    for(auto [w,h]:{std::pair{800,600},{1920,1080},{2560,1080},{720,960}}){
        auto f=hal::DisplayFit::fit(w,h,100);
        check(std::abs(w*f.x/(h*f.y)-4.f/3)<.0001f);
        check(std::max(f.x,f.y)==1 && std::abs(w*f.lens/h-1.6f)<.0001f);
        auto v=f.projectView(pose());
        check(v[0]==f.lens && v[5]==1 && v[10]==1);
    }
    const char puz[]="PUZVER 1\r\nFOG .3 .2 .1 1.2\r\nBGCOLOR .9 .8 .7\r\nE0000;Env;\nFOG 0 0 0 0";
    Effects fx({reinterpret_cast<const uint8_t*>(puz),sizeof(puz)-1});
    check(fx.air.fog[3]==1.2f && fx.air.sky[2]==.7f);
    check(Effects({}).air.fog[3]==0);
    Flip face{1,1920160,480,{"HEAD.TGA","HEAD_HAPPY.TGA","HEAD_PAIN.TGA"}};
    for(unsigned frame=0;frame<360;++frame){
        check(face.index(frame,Motion::Run)==0 && face.index(frame,Motion::Idle)==0);
        check(face.index(frame,Motion::Victory)==1 && face.index(frame,Motion::Impact)==2);
    }
    Flip fire{1,0,480,{"A","B","C"}};
    check(fire.index(2)==1 && fire.index(4)==2 && fire.index(6)==0);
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
    check(panel.buttons(false,true,true).size()==4);
    check(panel.buttons(false,true,true)!=panel.buttons(false,true,false));
    check(panel.buttons(false,true,false,20)!=panel.buttons(false,true,false,80));
    for(auto state:{Screen::Victory,Screen::Failure,Screen::Brief}){
        panel.show(state);
        check(panel.buttons(false,true).size()==3);
    }
    hal::Avi avi;
    std::istringstream bad("RIFFxxxxAVI LIST");
    check(!avi.index(bad));
}
