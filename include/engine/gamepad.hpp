#pragma once
#include "hal/hal.hpp"
namespace engine {
struct Gamepad {
    float x=0,y=0,zoom=0;
    int previous=0,ticks=0;
    void update(hal::Input& in,bool menu,bool selected,bool linking,bool running){
        using namespace hal;
        if(!in.usingPad){previous=ticks=0;return;}
        const auto& p=in.pad;
        int dx=int(p.held(Right)||p.hit(Right))-(p.held(Left)||p.hit(Left));
        int dy=int(p.held(Down)||p.hit(Down))-(p.held(Up)||p.hit(Up));
        int cycle=int(p.hit(RB))-p.hit(LB);
        if(menu){
            if(!dy) dy=int(p.ly>.48f)-int(p.ly<-.48f);
            if(!dx) dx=int(p.lx>.48f)-int(p.lx<-.48f);
            int dir=dx+3*dy;
            if(dir!=previous || (++ticks>=20 && ticks%6==0)){
                in.vertical=dy;in.horizontal=dx;
                if(dir!=previous) ticks=0;
            }
            previous=dir;
            if(cycle) in.horizontal=cycle;
            in.activate=p.hit(South)||p.hit(Start);
            in.menu=p.hit(East)||p.hit(Back);
            return;
        }
        previous=ticks=0;
        in.cycle=cycle;
        in.menu=p.hit(Back);
        in.activate=p.hit(Start);
        in.home=p.hit(RStick);
        in.orbit=p.rx*.045f;in.tilt=p.ry*.024f;
        zoom+=(p.rt-p.lt)*.16f;
        in.zoom=int(zoom);zoom-=in.zoom;
        if(running){
            in.x=in.y=0;
            if(p.hit(East)) in.reset=true;
            return;
        }
        x=std::clamp(x+(dx?dx*.55f:p.lx)*.016f,-.97f,.97f);
        y=std::clamp(y-(dy?dy*.55f:p.ly)*.0256f,-.675f,.83f);
        if(p.hit(RStick)) x=y=0;
        in.x=x;in.y=y;
        in.click=p.hit(South);
        if(p.hit(East)){
            if(selected || linking) in.cancel=true;
            else in.remove=true;
        }
        in.rotate=p.hit(West);
        in.reverse=p.hit(North) && selected;
        in.link=(p.hit(North) && !selected) || (linking && in.click);
        if(in.link) in.click=false;
    }
};
}
