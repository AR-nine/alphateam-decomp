#include "engine/mission.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace engine {
namespace {
constexpr float turn=1.57079632679f;
int direction(const Instance& a){return (int(std::round(std::remainder(a.angle*a.az,turn*4)/turn))+4)%4;}
bool arrow(const std::string& k){return k=="U0179" || k=="U0205";}
bool spring(const std::string& k){return k=="U0023" || k=="U0177" || k=="U0201";}
bool emitter(const std::string& k){return k=="U0198" || k=="U0204" || k=="OG0020";}
bool mirror(const std::string& k){return k=="U0200" || k=="U0132";}
bool contact(const std::string& k){
    return arrow(k) || spring(k) || k=="U0164" || k=="U0181" || k=="U0184" ||
           k=="U0198" || k=="U0045" || k=="U0175" || k=="U0197B" ||
           k=="OG0019B" || k=="OG0002B" || k=="OG0017B";
}
// PUZ heading 0 is -Y. Positive quarter turns rotate toward -X.
float along(const Instance& a,const Instance& b,int d,float tolerance){
    float x=b.x-a.x,y=b.y-a.y;
    if(std::abs(d%2?y:x)>tolerance) return -1;
    return (d<2?-1:1)*(d%2?x:y);
}
}
const char* soundName(Cue c){
    static const char* names[]={"CLICK001.DDS","U0179_ON.DDS","PLUNGER.DDS","OG0019A_OPENING.DDS",
        "PLACE.DDS","U0023_ON.DDS","LASER_ON.DDS","U0181_ON.DDS"};
    return names[unsigned(c)];
}
Mission::Mission(World& w,std::vector<Instance>& list):world(w),objects(list),layout(list){
    if(list.size()!=w.count) throw std::runtime_error("Actor count mismatch");
    for(unsigned i=0;i<w.count;++i)
        if(!w.actors[i].locked && list[i].visible && list[i].kind[0]=='U') tools.push_back(i);
}
unsigned Mission::panelIndex() const {
    for(unsigned i=0;i<world.count;++i) if(layout[i].kind=="OG0004") return i;
    return world.count;
}
unsigned Mission::doorIndex() const {
    for(unsigned i=0;i<world.count;++i) if(world.actors[i].goal) return i;
    return world.count;
}
bool Mission::open() const {
    for(unsigned i=0;i<world.count;++i)
        if(world.actors[i].goal && world.actors[i].active && world.actors[i].age>=29) return true;
    return false;
}
bool Mission::consume(Cue cue){
    unsigned mask=1u<<unsigned(cue);
    bool hit=(events&mask)!=0;
    events&=~mask;
    return hit;
}
bool Mission::available(unsigned i) const {
    return std::find(tools.begin(),tools.end(),i)!=tools.end();
}
bool Mission::store(unsigned i){
    if(phase!=Phase::Planning || !available(i) || !layout[i].visible) return false;
    layout[i].visible=false;
    world.actors[i].stored=true;
    reset();
    emit(Cue::Click);
    return true;
}
bool Mission::place(unsigned i,float x,float y,float z){
    if(phase!=Phase::Planning || !available(i) || !std::isfinite(x+y+z)) return false;
    for(unsigned j=0;j<world.count;++j){
        const auto& other=layout[j];
        if(i==j || !other.visible || other.kind[0]=='E' || other.kind.rfind("CU",0)==0) continue;
        if(std::abs(other.z-z)<32 && std::hypot(other.x-x,other.y-y)<38) return false;
    }
    auto& item=layout[i];
    item.x=x;item.y=y;item.z=z;item.visible=true;
    world.actors[i].stored=false;
    reset();
    emit(Cue::Click);
    return true;
}
bool Mission::editable(unsigned i) const {
    if(i>=world.count) return false;
    auto& k=layout[i].kind;
    return k=="OG0004" || available(i);
}
void Mission::select(unsigned i){
    if(phase!=Phase::Planning || !editable(i)) return;
    if(layout[i].kind=="OG0004"){
        world.actors[i].pending=true;
        emit(Cue::Click);
    } else {
        auto& a=layout[i];
        a.angle=turn*((direction(a)+1)%4);
        a.ax=a.ay=0;a.az=1;
        emit(Cue::Tile);
    }
}
void Mission::apply(const World& plan){
    if(phase!=Phase::Planning) return;
    for(unsigned i=0;i<world.count;++i){
        if(world.actors[i].locked || layout[i].kind[0]!='U') continue;
        for(unsigned j=0;j<plan.count;++j){
            auto name=plan.actors[j].name;
            std::string key(reinterpret_cast<const char*>(name.data),name.size);
            if(!name || !hal::equal(world.actors[i].name,key.c_str())) continue;
            Instance replacement(plan.actors[j]);
            if(replacement.kind==layout[i].kind) objects[i]=layout[i]=replacement;
        }
    }
}
void Mission::reset(){
    phase=Phase::Planning;
    walkers.clear();
    events=0;
    objects=layout;
    world.solved=false;
    for(unsigned i=0;i<world.count;++i){
        auto& a=world.actors[i];
        a.pending=a.active=false;
        a.age=a.received=0;
    }
}
void Mission::build(){
    edges.resize(world.count);
    for(unsigned i=0;i<world.count;++i){
        edges[i].fill(world.count);
        for(int d=0;d<4;++d){
            float best=1e8f;
            for(unsigned j=0;j<world.count;++j){
                auto& a=layout[i];auto& b=layout[j];
                if(!contact(b.kind) || !b.visible) continue;
                float reach=spring(a.kind)?432:((a.kind=="U0164" || b.kind=="U0164")?180:76);
                if(b.z-a.z>reach || a.z-b.z>std::max(reach,108.f)) continue;
                float delta=along(a,b,d,18);
                if(delta>1 && delta<best){edges[i][d]=j;best=delta;}
            }
        }
    }
}
void Mission::laser(unsigned i){
    emit(Cue::Laser);
    int d=direction(layout[i]);
    for(unsigned bounce=0;bounce<world.count;++bounce){
        unsigned hit=world.count;
        float best=1e8f;
        for(unsigned j=0;j<world.count;++j){
            auto& b=layout[j];
            if(!b.visible) continue;
            if(!mirror(b.kind) && b.kind!="OG0018B" && b.kind!="U0166") continue;
            float t=along(layout[i],b,d,32);
            if(t>1 && t<best && std::abs(b.z-layout[i].z)<80){hit=j;best=t;}
        }
        if(hit==world.count) break;
        world.actors[hit].pending=true;
        if(!mirror(layout[hit].kind)) break;
        d^=direction(layout[hit])%2?3:1;
        i=hit;
    }
}
void Mission::aim(Walker& w,unsigned target){
    if(target==world.count || ++w.steps>world.count*4){w.stopped=true;return;}
    auto& a=objects[w.id];auto& b=layout[target];
    w.target=target;w.travel=0;
    w.x=a.x;w.y=a.y;w.z=a.z;
    w.distance=std::hypot(b.x-a.x,b.y-a.y);
    float speed=layout[w.node].kind=="U0181" || layout[w.node].kind=="U0184"?13.f:7.5f;
    w.duration=std::max(1u,unsigned(std::ceil(w.distance/speed)));
}
void Mission::run(){
    if(phase!=Phase::Planning) return;
    reset();build();
    for(unsigned i=0;i<world.count;++i){
        if(!world.actors[i].solver && !world.actors[i].mobile) continue;
        auto& w=walkers.emplace_back(i,direction(layout[i]));
        aim(w,edges[i][w.heading]);
    }
    phase=walkers.empty()?Phase::Blocked:Phase::Running;
}
void Mission::advance(Walker& w){
    auto& a=objects[w.id];
    auto& b=layout[w.target];
    if(w.wait){
        a.playback={Motion::Press,15-w.wait};
        if(--w.wait==0){
            for(unsigned i=0;i<world.count;++i){
                if(world.actors[w.id].solver && world.actors[i].goal && world.actors[i].active){
                    aim(w,i);return;
                }
            }
            aim(w,edges[w.node][w.heading]);
        }
        return;
    }
    bool goal=world.actors[w.target].goal;
    if(goal && world.actors[w.target].age<29) return;
    float t=float(++w.travel)/w.duration;
    a.playback={Motion::Run,world.ticks};
    float desired=std::atan2(w.x-b.x,w.y-b.y);
    float yaw=a.angle*a.az;
    a.angle=yaw+std::clamp(std::remainder(desired-yaw,4*turn),-.27f,.27f);
    a.ax=a.ay=0;a.az=1;
    a.x=w.x+(b.x-w.x)*t;a.y=w.y+(b.y-w.y)*t;
    a.z=w.z+(b.z-w.z)*t+(w.jump?480*t*(1-t):0);
    if(!w.jump && world.ticks%12==0) emit(Cue::Step);
    if(w.travel<w.duration) return;
    if(goal){phase=Phase::Complete;return;}
    w.node=w.target;
    world.actors[w.node].pending=true;
    w.jump=spring(b.kind);
    if(arrow(b.kind)){w.heading=direction(b);emit(Cue::Tile);}
    else if(w.jump) emit(Cue::Jump);
    else if(b.kind=="U0181"){w.heading=direction(b);emit(Cue::Belt);}
    else if(world.actors[w.node].target || emitter(b.kind)){
        emit(Cue::Button);w.wait=15;return;
    }
    aim(w,edges[w.node][w.heading]);
}
void Mission::tick(){
    world.tick();
    for(unsigned i=0;i<world.count;++i){
        auto& a=world.actors[i];
        if(a.solver || a.mobile) objects[i].playback={};
        if(editable(i) && layout[i].kind!="OG0004"){
            auto& o=objects[i];
            float yaw=o.angle*o.az;
            o.angle=yaw+std::clamp(std::remainder(layout[i].angle*layout[i].az-yaw,4*turn),-.16f,.16f);
            o.ax=o.ay=0;o.az=1;
        }
        if(!a.active) continue;
        if(!a.age && emitter(layout[i].kind)) laser(i);
        if(a.goal){
            if(!a.age) emit(Cue::Door);
            float t=std::min(1.f,(a.age+1)/30.f);
            objects[i].z=layout[i].z+180*t*t*(3-2*t);
        }
    }
    if(phase!=Phase::Running) return;
    bool moving=false;
    for(auto& w:walkers) if(!w.stopped){advance(w);moving|=!w.stopped;}
    if(!moving) phase=Phase::Blocked;
}
}
