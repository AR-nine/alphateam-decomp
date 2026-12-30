#include "engine/effects.hpp"
#include <sstream>
#include <cmath>
#include <algorithm>
namespace engine {
Effects::Effects(Bytes b){
    if(!b) return;
    std::istringstream file(std::string(reinterpret_cast<const char*>(b.data),b.size));
    std::string line,key;
    while(std::getline(file,line) && line.find(';')==line.npos){
        std::istringstream row(line);
        row>>key;
        if(key=="FOG") for(auto& f:air.fog) row>>f;
        if(key=="BGCOLOR") row>>air.sky[0]>>air.sky[1]>>air.sky[2];
    }
}
void Effects::update(const Mission& m,const Toolbox& box,const std::vector<Instance>& items,const Scene& scene){
    triangles.clear();coronas.clear();
    air.lights.fill(0);
    for(int k=0;k<3;++k) air.fill[k]=.61f+.20f*air.fog[k]+.06f*air.sky[k];
    air.fill[3]=.52f;
    int n=0;
    float t=air.time=m.data().ticks/60.f;
    auto light=[&](float x,float y,float z,float intensity,unsigned rgb=0xff7825){
        if(n==32) return;
        air.colors[n]=((rgb>>16)&255)/255.f;
        air.colors[n+1]=((rgb>>8)&255)/255.f;
        air.colors[n+2]=(rgb&255)/255.f;
        for(float f:{x,y,z,intensity}) air.lights[n++]=f;
    };
    auto vertex=[&](float x,float y,float z,unsigned c,float a){
        triangles.push_back({x,y,z,0,0,1,0,0,0,0,(c>>16)/255.f,((c>>8)&255)/255.f,(c&255)/255.f,a});
    };
    auto disc=[&](float x,float y,float z,float radius,unsigned color,float opacity,bool upright=false){
        for(int i=0;i<16;++i){
            vertex(x,y,z,color,opacity);
            for(int j:{i,i+1}){
                float theta=j*.39269908f,d=radius*std::sin(theta);
                vertex(x+radius*std::cos(theta),y+(upright?0:d),z+(upright?d:0),color,0);
            }
        }
    };
    for(auto& burst:m.explosions()){
        float age=(m.data().ticks-burst.tick)/float(burst.duration);
        light(burst.x,burst.y,burst.z,(burst.primary?1.4f:.13f)*(1-age));
    }
    for(auto& r:m.rays()){
        float z=r[4]+48;
        for(int k:{0,1,3,3,2,0}){
            int p=(k&1)*2;
            vertex(r[p],r[p+1],z+(k<2?-4:4),0xff3820,.95f);
        }
        light(r[2],r[3],z,.95f,0xff2412);
        disc(r[2],r[3],z,32,0xff5623,1,true);
    }
    if(box.selected>=0 && box.hint==1 && m.state()==Phase::Planning)
        disc(box.cell.x,box.cell.y,box.cell.z+5,35,0x49ffbe,.22f);
    for(unsigned i=0;i<items.size();++i){
        const auto& o=items[i];
        if(!o.visible) continue;
        if(particles && o.kind[0]=='E'){
            auto model=scene.model(o.kind);
            if(!model) continue;
            for(auto& [mat,b]:model->batches){
                bool hot=mat.first=="LAVALAKE.TGA";
                if(!hot && mat.first!="WATERBOTTOM.TGA") continue;
                for(size_t j=0;j+2<b.vertices.size() && j<96;j+=3){
                    auto& v=b.vertices[j];
                    float f=std::fmod(t*.7f+j*.38f,1.f);
                    float x=o.x+(v.x+b.vertices[j+1].x+b.vertices[j+2].x)/3;
                    float y=o.y+(v.y+b.vertices[j+1].y+b.vertices[j+2].y)/3;
                    float z=o.z+(v.z+b.vertices[j+1].z+b.vertices[j+2].z)/3;
                    disc(x+12*f,y,z+(hot?90*f:120*f*(1-f)),12,hot?0xffba44:0xb8fbff,1-f,true);
                    if(hot) disc(x+35*f,y,z+160*f,22+44*f,0xad98ac,.25f*(1-f),true);
                }
            }
            continue;
        }
        if(o.kind=="T0001") light(o.x,o.y,o.z+34,.28f,0x34dbff);
        if(m.data().actors[i].active && (o.kind=="U0204" || o.kind=="U0198" || o.kind=="OG0033"))
            light(o.x,o.y,o.z+48,.4f+.08f*std::sin(t*6),0x539fff);
        bool agent=o.kind[0]=='T';
        auto visual=m.displayed(i);
        auto motion=visual.playback.motion;
        bool immersed=motion==Motion::Water || motion==Motion::Magma || motion==Motion::Goo || motion==Motion::Foliage;
        if(immersed && particles && visual.visible && visual.playback.tick<26){
            float f=visual.playback.tick/26.f;
            unsigned tint=motion==Motion::Water?0x9ceafa:motion==Motion::Magma?0xff7621:0x90bf47;
            for(int j=0;j<12;++j){
                float r=12+f*(34+8*(j%3));
                disc(visual.x+r*std::cos(j*.524f),visual.y+r*std::sin(j*.524f),
                     visual.z+8+200*f*(1-f),6,tint,1-f,true);
            }
        }
        if(shadows && (agent || o.kind[0]=='U') && !immersed && motion!=Motion::Fall && motion!=Motion::LoseBalance){
            float floor=o.z-260;
            for(auto& p:box.platforms())
                if(p.contains(o.x,o.y) && p.z<=o.z+4) floor=std::max(floor,p.z);
            if(floor==o.z-260) floor=o.z;
            disc(o.x+3,o.y+2,floor+1,agent?36:31,0x080819,agent?.57f:.34f);
        }
        auto& actor=m.data().actors[i];
        if(particles && actor.active && !agent && (actor.goal || o.kind=="OG0019B")){
            float pulse=std::max(0.f,1-actor.age/45.f);
            light(o.x,o.y,o.z+40,.045f+.11f*pulse);
        }
    }
}
void Effects::render(hal::IRenderer& renderer,Resources assets,const Matrix& view,const Mission& m,const Scene& scene){
    auto sprite=[&](std::string key,float x,float y,float z,float size){
        auto it=sprites.find(key);
        if(it==sprites.end()){
            auto b=assets.get("Map.pac",key.c_str());
            unsigned id=b?renderer.texture(hal::decodeTga(b)):0;
            it=sprites.emplace(key,id).first;
        }
        if(!it->second) return false;
        std::vector<Vertex> quad;
        float rx=size/std::max(.001f,std::hypot(view[0],view[4],view[8]));
        float ry=size/std::max(.001f,std::hypot(view[1],view[5],view[9]));
        for(int k:{0,1,3,3,2,0}){
            float u=k&1,v=k>>1;
            auto offset=[&](int i){return view[i]*rx*(2*u-1)+view[i+1]*ry*(1-2*v)-view[i+3]*6;};
            quad.push_back({x+offset(0),y+offset(4),z+offset(8),0,0,1,u,v,0,0,1,1,1,1});
        }
        renderer.sprites(it->second,quad);
        return true;
    };
    for(auto& burst:m.explosions()){
        unsigned now=m.data().ticks;
        float age=float(now-burst.tick)/burst.duration;
        if(age>=1) continue;
        auto& actor=m.data().actors[burst.source];
        auto model=scene.model(std::string(reinterpret_cast<const char*>(actor.kind.data),actor.kind.size));
        bool drawn=false;
        if(model){
            auto flip=model->flips.find("EXC001.TGA");
            if(flip!=model->flips.end()){
                auto& names=flip->second.names;
                auto frame=burst.frame(now,unsigned(names.size()));
                drawn=sprite(names[frame],burst.x,burst.y,burst.z+age*42,
                             (burst.primary?72.f:30.f)*(1+.42f*age));
                if(drawn && burst.primary && frame<12) explosionFrames|=1u<<frame;
            }
        }
        if(!drawn || (particles && burst.primary)){
            auto key="EXPLODE"+std::to_string(10000+burst.frame(now,16)).substr(1)+".TGA";
            sprite(key,burst.x,burst.y,burst.z+age*25,burst.primary?85:44);
        }
    }
    if(!particles) return;
    for(auto& ray:m.rays()){
        sprite("LASERBALL_0"+std::to_string(1+m.data().ticks/4%6)+".TGA",ray[0],ray[1],ray[4]+48,34);
        sprite("LAZERFLARE.TGA",ray[2],ray[3],ray[4]+48,43);
    }
}
void Effects::tvLamp(const Matrix& view,const Matrix& model,const Model& tv){
    if(!particles || !blue) return;
    for(auto& [material,batch]:tv.batches){
        if(material.first!="TVLIGHT.TGA" || batch.vertices.empty()) continue;
        // The FIN lamp mesh supplies the anchor. Face the CRN02 sprite
        // towards the current camera even when the robot turns.
        float center[3]{},right[3]{},up[3]{};
        for(int i=0;i<3;++i){
            for(auto& p:batch.vertices)
                center[i]+=model[i]*p.x+model[i+4]*p.y+model[i+8]*p.z;
            center[i]=center[i]/batch.vertices.size()+model[i+12];
            right[i]=view[4*i];up[i]=view[4*i+1];
        }
        float size=37.f+1.6f*std::sin(air.time*5);
        float a=size/std::max(.001f,std::hypot(right[0],right[1],right[2]));
        float b=size/std::max(.001f,std::hypot(up[0],up[1],up[2]));
        for(int k:{0,1,3,3,2,0}){
            float u=k&1,v=k>>1,p[3]{};
            for(int i=0;i<3;++i)
                p[i]=center[i]+right[i]*a*(2*u-1)+up[i]*b*(2*v-1)-view[4*i+3]*10;
            coronas.push_back({p[0],p[1],p[2],0,0,1,u,v,0,0,.8f,1,1,.72f});
        }
    }
}
}
