#pragma once
#include "scene.hpp"
#include <cmath>
#include <algorithm>
namespace engine {
// Orthographic camera. All input deltas are in viewport coordinates at 60 Hz.
struct Orbit {
    const bool training;
    float nearOffset=0;
    float yaw=-.185f,pitch=.762f,zoom=1,x=0,y=0;
    float targetYaw=yaw,targetPitch=pitch,targetZoom=1,vx=0,vy=0,ax=0,ay=0;
    int held=0,agent=0;
    bool tracking=false,running=false,fit=true;
    std::vector<unsigned> agents;
    Matrix basis() const {
        float w=zoom/980,h=w*1.6f,s=std::sin(pitch),c=std::cos(pitch);
        return multiply({w,0,0,0, 0,h*s,c/8192,0, 0,h*c,-s/8192,0, 0,0,0,1},pose(0,0,0,yaw));
    }
    Matrix view() const {auto v=basis();v[12]=x;v[13]=y;v[14]=nearOffset;return v;}
    Orbit(const World& world,const std::vector<Instance>& list)
        : training(world.training!=0){
        for(unsigned i=0;i<list.size();++i){
            auto& o=list[i];
            if(o.visible && o.kind.size()==5 && o.kind.find("T001")==0){
                if(world.actors[i].solver) agents.insert(agents.begin(),i);
                else agents.push_back(i);
            }
        }
        step({},list,false,true);
    }
    void step(const hal::Input& in,const std::vector<Instance>& list,bool run,bool init=false){
        if(run!=running || in.home || (run && in.cycle)){
            tracking=run && !agents.empty();running=run;fit=!tracking;
            if(tracking && in.cycle) agent=(agent+in.cycle+int(agents.size()))%int(agents.size());
            if(in.home || !run){targetYaw=-.185f;targetPitch=.762f;}
            vx=vy=ax=ay=0;
        }
        if(in.dx || in.dy || in.panX || in.panY || in.zoom){fit=tracking=false;}
        if(in.turn) targetYaw+=in.turn*.785398f;
        if(!in.held) held=0;
        else if(++held>20) targetYaw+=in.held*.035f;
        targetYaw+=in.orbit;
        targetPitch=std::clamp(targetPitch+in.tilt,.32f,1.42f);
        auto previous=basis();
        yaw+=(targetYaw-yaw)*.18f;pitch+=(targetPitch-pitch)*.18f;
        auto v=basis();
        if(!fit && !tracking && (previous[0]!=v[0] || previous[1]!=v[1] || previous[4]!=v[4] || previous[5]!=v[5])){
            // Preserve the ground point at viewport centre during manual orbit.
            float det=previous[0]*previous[5]-previous[4]*previous[1];
            float u=(previous[4]*y-previous[5]*x)/det;
            float q=(previous[1]*x-previous[0]*y)/det;
            x=-v[0]*u-v[4]*q;y=-v[1]*u-v[5]*q;
        }
        float nearest=0;
        float l=1e9f,r=-l,b=l,t=r;
        for(auto& o:list){
            if(!o.visible || o.kind.empty() || o.kind[0]=='E' || o.kind[0]=='B') continue;
            nearest=std::min(nearest,v[2]*o.x+v[6]*o.y+v[10]*o.z);
            float u=(v[0]*o.x+v[4]*o.y)/zoom;
            float q=(v[1]*o.x+v[5]*o.y+v[9]*o.z)/zoom;
            l=std::min(l,u);r=std::max(r,u);b=std::min(b,q);t=std::max(t,q);
        }
        // Keep the station trusses between the eye and the playfield out of
        // the training view. Leave space for jumps above the closest actor.
        nearOffset=training?-1.f-nearest+256.f/8192:0;
        if(r<l) l=r=b=t=0;
        float overview=1.38f/std::max(training?.72f:1.26f,std::max(r-l,t-b));
        if(fit) targetZoom=overview;
        if(tracking) targetZoom=std::max(.85f,overview*1.4f);
        if(in.zoom){ax=in.x;ay=in.y;targetZoom*=std::exp(.18f*in.zoom);}
        targetZoom=std::clamp(targetZoom,overview*.65f,4.f);
        float old=zoom;
        zoom+=(targetZoom-zoom)*(init?1.f:.2f);
        x=ax+(x-ax)*zoom/old;y=ay+(y-ay)*zoom/old;
        vx+=(in.dx*.024f-vx)*.2f;vy+=(in.dy*.035f-vy)*.2f;
        x+=vx+in.panX;y+=vy+in.panY;
        if(fit || tracking){
            float u=(l+r)/2,q=(t+b)/2;
            if(tracking){
                auto& o=list[agents[agent]];
                u=(v[0]*o.x+v[4]*o.y)/old;q=(v[1]*o.x+v[5]*o.y+v[9]*o.z)/old;
            }
            x+=(-zoom*u-x)*(init?1.f:.14f);
            y+=(.055f-zoom*q-y)*(init?1.f:.14f);
        }
        x=std::clamp(x,-zoom*r-.42f,-zoom*l+.42f);
        y=std::clamp(y,-zoom*t-.4f,-zoom*b+.4f);
    }
};
}
