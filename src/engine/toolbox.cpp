#include "engine/toolbox.hpp"
#include <cmath>
#include <algorithm>
namespace engine {
Toolbox::Toolbox(Mission& m,const std::vector<Instance>& list,const Scene& scene):mission(m),objects(list){
    for(auto i:m.inventory()){
        auto& a=list[i];
        slots.push_back({a.x,a.y,a.z});
    }
    for(auto& o:list){
        if(o.kind[0]!='E') continue;
        auto model=scene.model(o.kind);
        if(!model) continue;
        auto transform=o.matrix();
        for(auto box:model->floors){
            auto rotate=[&](float& x,float& y){
                float old=x;
                x=transform[0]*old+transform[4]*y;
                y=transform[1]*old+transform[5]*y;
            };
            rotate(box.x,box.y);
            rotate(box.ux,box.uy);
            rotate(box.vx,box.vy);
            box.x+=o.x;box.y+=o.y;box.z+=o.z;
            floors.push_back(box);
        }
    }
}
bool Toolbox::drop(unsigned id,float x,float y,const Matrix& v){
    float det=v[0]*v[5]-v[1]*v[4];
    if(std::abs(det)<1e-12f) return false;
    auto ray=[&](float z){
        float u=x-v[12]-v[8]*z,w=y-v[13]-v[9]*z;
        auto snap=[](float f){return std::round(f/10)*10;};
        return Point{snap((v[5]*u-v[4]*w)/det),snap((v[0]*w-v[1]*u)/det),z};
    };
    Point best{};
    bool found=false;
    for(auto& slot:slots){
        auto p=ray(slot.z);
        if(std::hypot(p.x-slot.x,p.y-slot.y)<=12) return mission.place(id,slot.x,slot.y,slot.z);
    }
    for(const auto& floor:floors){
        if(found && floor.z<=best.z) continue;
        auto p=ray(floor.z);
        if(floor.contains(p.x,p.y)){best=p;found=true;}
    }
    return found && mission.place(id,best.x,best.y,best.z);
}
void Toolbox::handle(const hal::Input& in,const Matrix& v){
    if(mission.state()!=Phase::Planning || in.reset || in.cancel || in.activate){
        route.clear();selected=-1;invalid=false;return;
    }
    auto& items=mission.inventory();
    int n=int(items.size());
    if(in.cycle && n) selected=selected<0?(in.cycle>0?0:n-1):(selected+n+in.cycle)%n;
    if(in.slot>0 && in.slot<=n) selected=in.slot-1;
    if(in.cycle || in.slot) invalid=false;
    if(in.reverse && selected>=0) invalid=!mission.reverse(items[selected]);
    if(!in.click && !in.put && !in.remove && !in.rotate && !in.link) return;
    invalid=false;
    if(in.y<=-.70555f && in.y>-.8f && in.click){
        if(in.x<-.64f && n>perPage) selected=first()+perPage<n?first()+perPage:0;
        return;
    }
    if(in.y>=.86667f) return;
    if(in.y<=-.80f && !in.put && !in.rotate){
        int item=first()+int((in.x+1)*.5f*perPage);
        if(item>=0 && item<n){
            if(in.remove) mission.store(items[item]);
            selected=selected==item && !in.remove?-1:item;
        }
        return;
    }
    unsigned pick=unsigned(objects.size());
    float best=.065f*.065f;
    for(unsigned i=0;i<objects.size();++i){
        auto& o=objects[i];
        const auto& a=mission.data().actors[i];
        bool port=route.empty()?a.outputs!=0:(a.pulley || a.inputs!=0);
        if(!o.visible || !(in.link?port:mission.editable(i))) continue;
        float z=o.z+(o.kind=="OG0004"?20:4);
        float dx=(v[0]*o.x+v[4]*o.y+v[8]*z+v[12]-in.x)*1.6f;
        float dy=v[1]*o.x+v[5]*o.y+v[9]*z+v[13]-in.y;
        if(dx*dx+dy*dy<best){best=dx*dx+dy*dy;pick=i;}
    }
    if(in.link){
        selected=-1;
        if(pick==objects.size() || route.size()>=12){invalid=true;return;}
        if(std::find(route.begin(),route.end(),pick)!=route.end()){route.clear();return;}
        route.push_back(pick);
        if(route.size()>1 && !mission.data().actors[pick].pulley){
            invalid=!mission.connect(route);
            route.clear();
        }
        return;
    }
    unsigned id=selected>=0?items[selected]:pick;
    if(in.remove){
        if(mission.store(id)) selected=int(std::find(items.begin(),items.end(),id)-items.begin());
    } else if(in.rotate || selected<0) mission.select(id);
    else if(drop(id,in.x,in.y,v)) selected=-1;
    else invalid=true;
}
}
