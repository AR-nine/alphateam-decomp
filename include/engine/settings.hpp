#pragma once
#include "profile.hpp"
#include "hal/host.hpp"
namespace engine {
struct Settings {
    int tab=0,row=0,device=0;
    bool capture=false,armed=false,exit=false;
    int rows() const {return tab==0?25:tab==1?11:6;}
    static float axis(const hal::Pad& p,int n){
        float axes[]={p.lx,p.ly,p.rx,p.ry,p.lt,p.rt};
        return axes[n/2]*(n%2?1:-1);
    }
    static int source(const hal::Input& i){
        if(i.scan) return i.scan;
        for(int b=0;b<hal::ButtonCount;++b) if(i.pad.pressed&(1u<<b)) return 520+b;
        for(int a=0;a<12;++a) if(axis(i.pad,a)>.65f) return 550+a;
        return 0;
    }
    static void bind(hal::Options& o,int index,int code){
        for(auto& b:o.bindings) if(b==code) b=0;
        o.bindings.at(index)=code;
    }
    // Returns true only on a persistent edit.
    bool update(const hal::Input& i,Profile& p,hal::Host& host){
        using namespace hal;
        auto& o=p.options;
        int x=int((1+i.x)*576),y=int((1-i.y)*360);
        exit=false;
        if(capture){
            if(i.scan==41 || i.remove){capture=false;return false;}
            if(!armed){armed=!i.pad.active();return false;}
            int code=source(i);
            if(!code) return false;
            bind(o,row-6,code);
            capture=false;return true;
        }
        if(i.menu || (i.click && y>=655 && x>880)){exit=true;return false;}
        int change=int(i.pad.hit(RB))-i.pad.hit(LB);
        if(change || (i.slot>=1 && i.slot<=3) || (i.click && y>=70 && y<122 && x>=36 && x<1116)){
            tab=change?(tab+3+change)%3:i.click?(x-36)/360:i.slot-1;
            row=0;return false;
        }
        if(i.click && y>=565 && y<651 && tab==0){++device;return false;}
        if(i.vertical || i.zoom) row=(row+rows()+i.vertical-(i.zoom>0)+(i.zoom<0))%rows();
        if(i.click || i.remove){
            if(x<36 || x>=1116 || y<132 || y>=548) return false;
            int n=(x-36)/540*13+(y-132)/32;
            if(n>=rows()) return false;
            row=n;
        }else if(!i.activate && !i.horizontal && !i.pad.hit(West)) return false;
        int dir=i.remove || i.horizontal<0?-1:1;
        if(!tab){
            if(row==5){host.rescan();device=0;return false;}
            if(row>=6){
                if(i.remove || i.pad.hit(West)){bind(o,row-6,0);return true;}
                capture=true;armed=!i.pad.active();return false;
            }
        }
        if(tab==1 && row==8){p.effects=!p.effects;return true;}
        if(tab==2){
            if(!row){p.volume=(p.volume+105+5*dir)%105;return true;}
            if(row==4){p.russian=!p.russian;return true;}
            if(row==5){p.mute=!p.mute;return true;}
        }
        int k=!tab?Dead+row:tab==1?(row<8?row:ShowFps+row-9):Music+row-1;
        int& n=o.v[k];
        n+=dir*(k==FrameLimit || Options::high[k]<5?1:5);
        if(n>Options::high[k]) n=Options::low[k];
        if(n<Options::low[k]) n=Options::high[k];
        return true;
    }
};
struct Remap {
    unsigned last=0,hits=0;
    bool virtualCursor=false;
    float oldX=0,oldY=0;
    void prepare(hal::Input& i,const hal::Options& o){
        auto raw=i;
        if(i.click || i.remove || i.x!=oldX || i.y!=oldY) virtualCursor=false;
        oldX=i.x;oldY=i.y;
        unsigned held=0;
        float motion[10]{};
        float* axes[]={&i.pad.lx,&i.pad.ly,&i.pad.rx,&i.pad.ry,&i.pad.lt,&i.pad.rt};
        for(int n=0;n<19;++n){
            int b=o.bindings[n];
            if(!b) continue;
            float v=0;
            if(b<512){
                v=raw.keys[b] || raw.scan==b;
                if(raw.scan==b){
                    i.activate=i.remove=i.rotate=i.link=i.reverse=i.reset=i.menu=i.put=i.cancel=false;
                    i.director=i.home=i.mute=i.debug=i.all=false;
                    i.page=i.slot=i.cycle=i.turn=0;
                }
                if(v) i.dx=i.dy=i.held=0;
            }else if(b<550){
                unsigned mask=1u<<(b-520);
                v=(raw.pad.pressed|raw.pad.down)&mask?1:0;
                i.pad.pressed&=~mask;i.pad.down&=~mask;
            }else{
                v=std::max(0.f,Settings::axis(raw.pad,b-550));
                if(v) *axes[(b-550)/2]=0;
            }
            if(n<10){
                motion[n]=v;
                if(v && n<4) virtualCursor=true;
                if(v) i.usingPad=true;
            }
            if(v>.5f) held|=1u<<n;
        }
        if(virtualCursor) i.usingPad=true;
        hits=held&~last;last=held;
        for(int j=0;j<4;++j) if(motion[j*2] || motion[j*2+1]) *axes[j]=motion[j*2+1]-motion[j*2];
        if(motion[8]) i.pad.lt=motion[8];
        if(motion[9]) i.pad.rt=motion[9];
        for(int j=0;j<4;++j) *axes[j]*=o.v[hal::Stick]*.01f;
    }
    void finish(hal::Input& i,const hal::Options& o){
        bool* fields[]={&i.click,&i.remove,&i.rotate,&i.link,&i.reverse,&i.activate,&i.reset,nullptr,&i.menu};
        for(int n=10;n<19;++n) if(hits&(1u<<n)){
            if(n==17) i.cycle=1;
            else *fields[n-10]=true;
        }
        float speed=i.usingPad?1.f:o.v[hal::Mouse]*.01f;
        i.orbit*=o.v[hal::InvertX]?-speed:speed;
        i.tilt*=o.v[hal::InvertY]?-speed:speed;
        i.panX*=speed;i.panY*=speed;
    }
};
}
