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
    int agent=0;
    // Orthographic rays enter the room through its ceiling or a near wall.
    // Keep the orbit pivot on the playable side of all four walls.
    bool bounded=false;
    float left=0,right=0,bottom=0,top=0,floorZ=0,lowest=0,ceiling=0;
    void room(const std::vector<Platform>& floors,const std::vector<Instance>& list){
        if(training || floors.empty()) return;
        bounded=true;
        left=bottom=lowest=1e9f;right=top=floorZ=-1e9f;
        for(auto& p:floors){
            float dx=std::abs(p.ux)*p.width+std::abs(p.vx)*p.depth;
            float dy=std::abs(p.uy)*p.width+std::abs(p.vy)*p.depth;
            left=std::min(left,p.x-dx);right=std::max(right,p.x+dx);
            bottom=std::min(bottom,p.y-dy);top=std::max(top,p.y+dy);
            lowest=std::min(lowest,p.z);
            floorZ=std::max(floorZ,p.z);
        }
        ceiling=floorZ+240;
        for(auto& o:list){
            if(!o.visible || o.kind.empty() || o.kind[0]=='E' || o.kind[0]=='B') continue;
            left=std::min(left,o.x);right=std::max(right,o.x);
            bottom=std::min(bottom,o.y);top=std::max(top,o.y);
            ceiling=std::max(ceiling,o.z+96);
        }
    }
    std::array<float,4> cutaway() const {
        if(!bounded) return {};
        auto v=basis();
        // Positive depth gradient means the low side faces the eye.
        // Wall meshes overlap the edge of a floor by up to half a tile.
        float dx=std::min(40.f,(right-left)*.1f),dy=std::min(40.f,(top-bottom)*.1f);
        return {v[2]>0?left+dx:right-dx,v[6]>0?bottom+dy:top-dy,ceiling,lowest+48};
    }
    bool tracking=false,running=false,fit=true;
    std::vector<unsigned> agents;
    Matrix basis() const {
        float w=zoom/980,h=w*1.6f,s=std::sin(pitch),c=std::cos(pitch);
        return multiply({w,0,0,0, 0,h*s,c/8192,0, 0,h*c,-s/8192,0, 0,0,0,1},pose(0,0,0,yaw));
    }
    Matrix view() const {auto v=basis();v[12]=x;v[13]=y;v[14]=nearOffset;return v;}
    Orbit(const World& world,const std::vector<Instance>& list,const std::vector<Platform>& floors={})
        : training(world.training!=0){
        for(unsigned i=0;i<list.size();++i){
            auto& o=list[i];
            if(o.visible && o.kind.size()==5 && o.kind.find("T001")==0){
                if(world.actors[i].solver) agents.insert(agents.begin(),i);
                else agents.push_back(i);
            }
        }
        room(floors,list);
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
        targetYaw+=in.orbit+.035f*(in.held?in.held:in.turn);
        targetPitch=std::clamp(targetPitch+in.tilt,.32f,1.42f);
        auto previous=basis();
        yaw+=(targetYaw-yaw)*.18f;pitch+=(targetPitch-pitch)*.18f;
        float wrap=yaw-std::remainder(yaw,6.2831853f);
        yaw-=wrap;targetYaw-=wrap;
        auto v=basis();
        if(!fit && !tracking && (previous[0]!=v[0] || previous[1]!=v[1] || previous[4]!=v[4] || previous[5]!=v[5])){
            // Preserve the ground point at viewport centre during manual orbit.
            float det=previous[0]*previous[5]-previous[4]*previous[1];
            float offset=y+previous[9]*floorZ;
            float u=(previous[4]*offset-previous[5]*x)/det;
            float q=(previous[1]*x-previous[0]*offset)/det;
            x=-v[0]*u-v[4]*q;y=-v[1]*u-v[5]*q-v[9]*floorZ;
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
        if(bounded){
            for(float a:{left,right}) for(float d:{bottom,top}){
                float u=(v[0]*a+v[4]*d)/zoom;
                float q=(v[1]*a+v[5]*d+v[9]*floorZ)/zoom;
                l=std::min(l,u);r=std::max(r,u);b=std::min(b,q);t=std::max(t,q);
            }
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
        if(bounded){
            auto m=basis();
            float det=m[0]*m[5]-m[4]*m[1],offset=y+m[9]*floorZ;
            float u=std::clamp((m[4]*offset-m[5]*x)/det,left,right);
            float q=std::clamp((m[1]*x-m[0]*offset)/det,bottom,top);
            x=-m[0]*u-m[4]*q;y=-m[1]*u-m[5]*q-m[9]*floorZ;
        }
    }
};
}
