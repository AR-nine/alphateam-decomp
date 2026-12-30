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
        for(auto& pair:model->batches){
            auto& v=pair.second.vertices;
            for(size_t j=0;j+2<v.size();j+=3){
                std::array<Point,3> tri{};
                for(int n=0;n<3;++n){
                    auto& p=v[j+n];
                    auto component=[&](int k){
                        return transform[k]*p.x+transform[k+4]*p.y+transform[k+8]*p.z+transform[k+12];
                    };
                    tri[n]={component(0),component(1),component(2)};
                }
                auto [a,b,c]=tri;
                if(std::abs(a.z-b.z)>1 || std::abs(a.z-c.z)>1) continue;
                if(std::abs((b.x-a.x)*(c.y-a.y)-(c.x-a.x)*(b.y-a.y))<50) continue;
                for(auto& anchor:list){
                    if(anchor.kind[0]!='U' && anchor.kind[0]!='T' && anchor.kind.rfind("OG001",0)!=0) continue;
                    if(std::abs(anchor.z-a.z)>5) continue;
                    for(auto& point:tri) point.z=anchor.z;
                    floors.push_back(tri);break;
                }
            }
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
    for(auto& tri:floors){
        auto [a,b,c]=tri;
        if(found && a.z<=best.z) continue;
        auto p=ray(a.z);
        auto side=[&](Point s,Point t){return (t.x-s.x)*(p.y-s.y)-(t.y-s.y)*(p.x-s.x);};
        float u=side(a,b),w=side(b,c),q=side(c,a);
        if(std::min({u,w,q})>=0 || std::max({u,w,q})<=0){best=p;found=true;}
    }
    return found && mission.place(id,best.x,best.y,best.z);
}
void Toolbox::handle(const hal::Input& in,const Matrix& v){
    if(mission.state()!=Phase::Planning || in.reset || in.cancel || in.activate){
        selected=-1;invalid=false;return;
    }
    auto& items=mission.inventory();
    int n=int(items.size());
    if(in.cycle && n) selected=selected<0?(in.cycle>0?0:n-1):(selected+n+in.cycle)%n;
    if(in.slot>0 && in.slot<=n) selected=in.slot-1;
    if(in.cycle || in.slot) invalid=false;
    if(!in.click && !in.put && !in.remove && !in.rotate) return;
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
        if(!o.visible || !mission.editable(i)) continue;
        float z=o.z+(o.kind=="OG0004"?20:4);
        float dx=(v[0]*o.x+v[4]*o.y+v[8]*z+v[12]-in.x)*1.6f;
        float dy=v[1]*o.x+v[5]*o.y+v[9]*z+v[13]-in.y;
        if(dx*dx+dy*dy<best){best=dx*dx+dy*dy;pick=i;}
    }
    unsigned id=selected>=0?items[selected]:pick;
    if(in.remove){
        if(mission.store(id)) selected=int(std::find(items.begin(),items.end(),id)-items.begin());
    } else if(in.rotate || selected<0) mission.select(id);
    else if(drop(id,in.x,in.y,v)) selected=-1;
    else invalid=true;
}
}
