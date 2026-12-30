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
    triangles.clear();
    air.lights.fill(0);
    int n=0;
    float t=air.time=m.data().ticks/60.f;
    auto light=[&](float x,float y,float z,float intensity){
        if(n==32) return;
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
    for(auto& r:m.rays()){
        float z=r[4]+48;
        for(int k:{0,1,3,3,2,0}){
            int p=(k&1)*2;
            vertex(r[p],r[p+1],z+(k<2?-4:4),0xff3820,.95f);
        }
        light(r[2],r[3],z,.95f);
        disc(r[2],r[3],z,32,0xff5623,1,true);
    }
    if(box.selected>=0 && m.state()==Phase::Planning)
        for(auto& p:box.targets()) disc(p.x,p.y,p.z+5,55,0x49ffbe,.62f+.2f*std::sin(t*4));
    for(unsigned i=0;i<items.size();++i){
        const auto& o=items[i];
        if(!o.visible) continue;
        if(particles && o.kind[0]=='E'){
            auto model=scene.model(o.kind);
            if(!model) continue;
            for(auto& [mat,b]:model->batches){
                bool hot=mat.first.find("LAVA")==0;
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
        bool agent=o.kind[0]=='T';
        if(shadows && (agent || o.kind[0]=='U')){
            float floor=o.z-260;
            for(auto& p:box.platforms())
                if(p.contains(o.x,o.y) && p.z<=o.z+4) floor=std::max(floor,p.z);
            if(floor==o.z-260) floor=o.z;
            disc(o.x+9,o.y+7,floor+3,agent?72:58,0x080819,.82f);
        }
        if(particles && m.data().actors[i].active && !agent){
            light(o.x,o.y,o.z+40,.52f);
            for(int j=0;j<6;++j){
                float f=std::fmod(t*1.6f+j*.17f,1.f);
                disc(o.x+f*50*std::sin(j*5.f),o.y+f*40*std::cos(j*5.f),o.z+35+180*f*(1-f),9,0xffdd67,1-f,true);
            }
        }
    }
}
}
