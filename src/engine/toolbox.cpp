#include "engine/toolbox.hpp"
#include <cmath>
#include <algorithm>
namespace engine {
Toolbox::Toolbox(Mission& m,const std::vector<Instance>& list,const Scene& scene):mission(m),objects(list){
    for(auto i:m.inventory()){
        auto& a=list[i];
        slots.push_back({a.x,a.y,a.z});
    }
    floors=scene.platforms(list);
}
bool Toolbox::locate(float x,float y,const Matrix& v,Point& best) const {
    auto ray=[&](float z){
        auto p=unproject(v,x,y,z);
        if(!p.valid) return Point{1e20f,1e20f,z};
        return Point{std::round(p.x/10)*10,std::round(p.y/10)*10,z};
    };
    bool found=false;
    for(auto& slot:slots){
        auto p=ray(slot.z);
        if(std::hypot(p.x-slot.x,p.y-slot.y)<=12) {best=slot;return true;}
    }
    for(float z:mission.placementLayers()){
        if(found && z<=best.z) continue;
        auto p=ray(z);
        if(mission.hasFloor(p.x,p.y,z)){best=p;found=true;}
    }
    return found;
}
void Toolbox::preview(const hal::Input& in,const Matrix& v){
    hint=0;pointed=hover=-1;angle=0;
    if(mission.state()!=Phase::Planning || std::abs(in.x)>1 || std::abs(in.y)>1) return;
    if(rackInput && in.y<=-.8f){hover=first()+int((in.x+1)*4.5f);return;}
    if(rackInput && (in.y<-.70555f || in.y>.86667f)) return;
    if(selected>=0){
        auto id=mission.inventory()[selected];
        angle=objects[id].angle*objects[id].az;
        if(locate(in.x,in.y,v,cell)) hint=mission.canPlace(id,cell.x,cell.y,cell.z)?1:2;
        return;
    }
    float nearest=.065f;
    for(unsigned i=0;i<objects.size();++i){
        auto& o=objects[i];auto& a=mission.data().actors[i];
        if(!o.visible || !(mission.editable(i) || a.inputs || a.outputs || a.pulley)) continue;
        auto p=project(v,o.x,o.y,o.z+4);
        if(!p.valid) continue;
        float dx=(p.x-in.x),dy=p.y-in.y;
        float d=std::hypot(dx*1.6f/lens,dy);
        if(d<nearest){pointed=int(i);cell={o.x,o.y,o.z};hint=3;angle=o.angle*o.az;nearest=d;}
    }
    if(!hint && locate(in.x,in.y,v,cell)) hint=4;
}
void Toolbox::contextAction(int action){
    if(selected<0 || selected>=int(mission.inventory().size()) || mission.state()!=Phase::Planning) return;
    unsigned id=mission.inventory()[selected];
    invalid=false;
    switch(action){
        case 0: invalid=!mission.select(id,3);break;
        case 1: invalid=!mission.select(id);break;
        case 2:
            if(!mission.reverse(id)) invalid=!mission.select(id,2);
            break;
        case 3:
            route.clear();linkMode=true;
            if(mission.data().actors[id].outputs) route.push_back(id);
            selected=-1;break;
        case 4: invalid=!mission.store(id);break;
    }
}
void Toolbox::handle(const hal::Input& raw,const Matrix& v){
    auto in=raw;
    if(rackInput && in.click && in.y<=-.70555f && in.y>-.8f && in.x>=.4f){
        float x=(in.x+1)*576;
        in.click=false;
        if(x<920){linkMode=!linkMode;route.clear();selected=-1;}
        else if(x<1032) in.reverse=true;
        else in.cancel=true;
    }
    if(in.click && linkMode && (!rackInput || (in.y>-.70555f && in.y<.86667f))){in.link=true;in.click=false;}
    if(in.slot || in.cycle || (rackInput && in.click && in.y<=-.8f)){route.clear();linkMode=false;}
    if(mission.state()!=Phase::Planning || in.reset || in.cancel || in.activate){
        route.clear();selected=-1;invalid=false;linkMode=false;return;
    }
    auto& items=mission.inventory();
    int n=int(items.size());
    if(in.cycle && n) selected=selected<0?(in.cycle>0?0:n-1):(selected+n+in.cycle)%n;
    if(in.slot>0 && first()+in.slot<=n) selected=first()+in.slot-1;
    if(in.cycle || in.slot) invalid=false;
    if(in.reverse && selected>=0) invalid=!mission.reverse(items[selected]);
    if(!in.click && !in.put && !in.remove && !in.rotate && !in.link) return;
    invalid=false;
    if(rackInput && in.y<=-.70555f && in.y>-.8f && in.click){
        if(in.x<-.64f && n>perPage) selected=first()+perPage<n?first()+perPage:0;
        return;
    }
    if(rackInput && in.y>=.86667f) return;
    if(rackInput && in.y<=-.80f && !in.put && !in.rotate){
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
        auto p=project(v,o.x,o.y,z);
        if(!p.valid) continue;
        float dx=(p.x-in.x)*1.6f/lens,dy=p.y-in.y;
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
    if(in.click && selected<0 && pick<objects.size()){
        auto pos=std::find(items.begin(),items.end(),pick);
        if(pos!=items.end()){selected=int(pos-items.begin());return;}
    }
    if(in.remove){
        if(mission.store(id)) selected=int(std::find(items.begin(),items.end(),id)-items.begin());
    } else if(in.rotate || selected<0){
        if(id<objects.size()) invalid=!mission.select(id);
    } else if(locate(in.x,in.y,v,cell) && mission.place(id,cell.x,cell.y,cell.z)) selected=-1;
    else invalid=true;
}
}
