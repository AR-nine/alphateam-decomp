#include "engine/mission.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace engine {
namespace {
constexpr float turn=1.57079632679f;
int direction(const Instance& a){return (int(std::round(std::remainder(a.angle*a.az,turn*4)/turn))+4)%4;}
bool arrow(const std::string& k){return k=="U0179" || k=="U0205";}
bool spring(const std::string& k){return k=="U0023" || k=="U0177" || k=="U0201" || k=="U0004" || k=="U0017" || k=="U0022" || k=="U0027" || k=="U0206";}
bool emitter(const std::string& k){return k=="U0198" || k=="U0204" || k=="OG0020";}
bool mirror(const std::string& k){return k=="U0200" || k=="U0132";}
bool breakable(const std::string& k){
    return k=="OG0032" || k=="OG0037" || k=="OG0038" || k=="OG0056" ||
           k=="OG0057" || k=="OG0058" || k=="OG0059" || k=="OG0044";
}
bool terminal(const std::string& k){
    return k=="OG0016B" || k=="OG0015B" || k=="OG0018B" || k=="OG0053" || k=="U0078";
}
bool specialist(const std::string& agent,const std::string& k){
    if(k=="OG0016B") return agent=="T0012";
    if(k=="OG0015B") return agent=="T0014";
    if(k=="OG0018B") return agent=="T0015";
    if(k=="U0078" || k=="OG0053") return agent=="T0016";
    return true;
}
bool contact(const std::string& k){
    return terminal(k) || k=="OG0033" || k=="U0033" || k=="U0026" || k=="U0186" ||
           k=="U0188" || k=="U0071" || k=="U0067" || k=="U0057" || k=="U0038" ||
           arrow(k) || spring(k) || k=="U0164" || k=="U0181" || k=="U0184" ||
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
        "THUD.DDS","U0023_ON.DDS","LASER_ON.DDS","U0181_ON.DDS",
        "PLACE.DDS","CLICK003.DDS","T0011_VICTORY.DDS","WIPE_OUT.DDS","EXPLOSION_1.DDS",
        "OG0033_ACTIVATED.DDS","BUZZ001.DDS"};
    static_assert(sizeof(names)/sizeof(*names)==unsigned(Cue::Count));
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
    emit(Cue::Place);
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
        emit(Cue::Rotate);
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
            if(replacement.kind==layout[i].kind){
                objects[i]=layout[i]=replacement;
                world.actors[i].negative=plan.actors[j].negative;
                world.actors[i].stored=false;
            }
        }
    }
}
void Mission::reset(){
    phase=Phase::Planning;
    walkers.clear();
    beams.clear();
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
                if(b.z-a.z>reach || a.z-b.z>std::max(reach,180.f)) continue;
                float delta=along(a,b,d,18);
                if(delta>1 && delta<best){edges[i][d]=j;best=delta;}
            }
        }
    }
}
void Mission::laser(unsigned i){
    emit(Cue::Laser);
    bool hostile=layout[i].kind=="OG0020";
    int d=direction(layout[i]),vertical=0;
    for(unsigned bounce=0;bounce<world.count;++bounce){
        unsigned hit=world.count;
        float best=1e8f;
        for(unsigned j=0;j<world.count;++j){
            auto& b=layout[j];
            if(!b.visible) continue;
            if(!objects[j].visible) continue;
            if(!mirror(b.kind) && b.kind!="OG0018B" && b.kind!="U0166" && !breakable(b.kind)) continue;
            if(vertical){
                if(b.kind!="U0132" || std::hypot(b.x-layout[i].x,b.y-layout[i].y)>48) continue;
                float diff=(b.z-layout[i].z)*vertical;
                if(diff>1 && diff<best){hit=j;best=diff;}
                continue;
            }
            float t=along(layout[i],b,d,32);
            if(t>1 && t<best && std::abs(b.z-layout[i].z)<80){hit=j;best=t;}
        }
        if(hostile && !vertical){
            auto& a=layout[i];
            auto length=std::min(best,5000.f);
            float dx=d==1?-length:d==3?length:0;
            float dy=d==0?-length:d==2?length:0;
            beams.push_back({a.x,a.y,a.x+dx,a.y+dy,a.z});
        }
        if(hit==world.count || breakable(layout[hit].kind)) break;
        world.actors[hit].pending=true;
        if(!mirror(layout[hit].kind)) break;
        if(layout[hit].kind=="U0132"){
            if(vertical){
                d=(direction(layout[hit])+2)%4;
                vertical=0;
            } else vertical=world.actors[hit].negative?-1:1;
        } else d^=direction(layout[hit])%2?3:1;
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
    for(unsigned i=0;i<world.count;++i)
        if(layout[i].kind=="OG0020" && !world.actors[i].tag) world.actors[i].pending=true;
    for(unsigned i=0;i<world.count;++i){
        if(!world.actors[i].solver && !world.actors[i].mobile) continue;
        if(!layout[i].visible) continue;
        auto& w=walkers.emplace_back(i,direction(layout[i]));
        aim(w,edges[i][w.heading]);
    }
    phase=walkers.empty()?Phase::Blocked:Phase::Running;
    if(walkers.empty()) emit(Cue::Fail);
}
void Mission::advance(Walker& w){
    auto& a=objects[w.id];
    auto& b=layout[w.target];
    if(w.waiting){
        for(unsigned i=0;i<world.count;++i){
            if(world.actors[i].goal && world.actors[i].active){
                w.waiting=false;aim(w,i);return;
            }
        }
        if(++w.stalled>=360) w.stopped=true;
        return;
    }
    if(w.wait){
        a.playback={Motion::Press,15-w.wait};
        if(--w.wait==0){
            for(unsigned i=0;i<world.count;++i){
                if(world.actors[w.id].solver && world.actors[i].goal && world.actors[i].active){
                    aim(w,i);return;
                }
            }
            if(world.actors[w.id].solver && edges[w.node][w.heading]==world.count){
                w.waiting=true;w.stalled=0;
            } else aim(w,edges[w.node][w.heading]);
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
    if(goal){phase=Phase::Complete;emit(Cue::Victory);return;}
    w.node=w.target;
    world.actors[w.node].pending=true;
    w.jump=spring(b.kind) || b.kind=="U0188" || b.kind=="U0186" || b.kind=="U0038";
    if(b.kind=="OG0033"){
        for(unsigned i=0;i<world.count;++i){
            auto& out=layout[i];
            if(i==w.node || out.kind!="OG0033" || !out.visible) continue;
            if(world.actors[w.node].target &&
               !hal::equal(world.actors[i].tag,std::string(reinterpret_cast<const char*>(world.actors[w.node].target.data),world.actors[w.node].target.size).c_str())) continue;
            emit(Cue::Warp);
            a.x=out.x;a.y=out.y;a.z=out.z;
            w.node=i;w.heading=direction(out);world.actors[i].pending=true;
            aim(w,edges[i][w.heading]);return;
        }
        w.stopped=true;return;
    }
    if(b.kind=="U0026" || b.kind=="U0184" || b.kind=="U0038") w.heading=direction(b);
    if(b.kind=="U0057"){
        for(auto& other:walkers) if(other.id!=w.id && other.stopped &&
            std::hypot(objects[other.id].x-a.x,objects[other.id].y-a.y)<90){
            other.stopped=false;other.heading=direction(b);
            aim(other,edges[w.node][other.heading]);
        }
    }
    if(arrow(b.kind)){w.heading=direction(b);emit(Cue::Tile);}
    else if(w.jump) emit(Cue::Jump);
    else if(b.kind=="U0181"){w.heading=direction(b);emit(Cue::Belt);}
    else if(world.actors[w.node].target || emitter(b.kind) || b.kind=="U0045" || b.kind=="U0175"){
        emit(Cue::Button);w.wait=15;return;
    }
    aim(w,edges[w.node][w.heading]);
}
void Mission::explode(unsigned index){
    emit(Cue::Explode);
    const auto& center=objects[index];
    for(unsigned i=0;i<world.count;++i){
        auto& b=objects[i];
        if(!breakable(b.kind) || std::abs(b.z-center.z)>100 || std::hypot(b.x-center.x,b.y-center.y)>155) continue;
        b.visible=false;
        world.actors[i].pending=true;
    }
    if(center.kind=="U0197A") objects[index].visible=false;
}
void Mission::simulate(){
    // Reserve destinations from a common tick snapshot before any contact fires.
    struct Move {float x,y,z;bool wait=false;};
    std::vector<Move> moves;
    for(auto& w:walkers){
        auto& a=objects[w.id];auto& b=layout[w.target];
        Move p{a.x,a.y,a.z};
        if(!w.stopped && !w.wait && !w.waiting && !(world.actors[w.target].goal && world.actors[w.target].age<29)){
            float t=float(w.travel+1)/w.duration;
            p={w.x+(b.x-w.x)*t,w.y+(b.y-w.y)*t,w.z+(b.z-w.z)*t+(w.jump?480*t*(1-t):0)};
        }
        moves.push_back(p);
    }
    for(size_t i=0;i<moves.size();++i) for(size_t j=i+1;j<moves.size();++j){
        auto& p=moves[i];auto& q=moves[j];
        if(std::abs(p.z-q.z)>39 || std::hypot(p.x-q.x,p.y-q.y)>=26) continue;
        auto& a=objects[walkers[i].id];auto& b=objects[walkers[j].id];
        if(std::hypot(p.x-q.x,p.y-q.y)>std::hypot(a.x-b.x,a.y-b.y)) continue;
        if(std::hypot(p.x-b.x,p.y-b.y)>=26) q.wait=true;
        else if(std::hypot(q.x-a.x,q.y-a.y)>=26) p.wait=true;
        else p.wait=q.wait=true;
    }
    bool moving=false;
    for(size_t j=0;j<walkers.size();++j){
        auto& w=walkers[j];
        if(w.stopped) continue;
        const auto& p=moves[j];
        if(p.wait && !w.wait && !w.waiting){
            if(++w.stalled>90) w.stopped=true;
            moving|=!w.stopped;
            continue;
        }
        if(!w.waiting) w.stalled=0;
        auto& a=objects[w.id];
        for(auto& beam:beams){
            float x=std::clamp(p.x,std::min(beam[0],beam[2]),std::max(beam[0],beam[2]));
            float y=std::clamp(p.y,std::min(beam[1],beam[3]),std::max(beam[1],beam[3]));
            if(std::abs(p.z-beam[4])<45 && std::hypot(p.x-x,p.y-y)<12) w.stopped=true;
        }
        for(unsigned i=0;i<world.count && !w.stopped;++i){
            auto& o=objects[i];
            if(!o.visible || std::abs(o.z-p.z)>50 || std::hypot(o.x-p.x,o.y-p.y)>21) continue;
            if(breakable(o.kind)){
                if(a.kind=="T0013"){explode(i);continue;}
                if(++w.obstructed<120){moving=true;break;}
                w.stopped=true;
            }
            if(o.kind=="OG0007" && !world.actors[i].active) w.stopped=true;
            if(world.actors[i].goal && !world.actors[i].active) w.stopped=true;
        }
        if(w.stopped) continue;
        if(w.obstructed){
            bool obstacle=false;
            for(auto& o:objects)
                if(o.visible && breakable(o.kind) && std::abs(o.z-p.z)<=50 && std::hypot(o.x-p.x,o.y-p.y)<=21) obstacle=true;
            if(obstacle) continue;
            w.obstructed=0;
        }
        if(!specialist(a.kind,layout[w.target].kind) && w.travel+1>=w.duration){w.stopped=true;continue;}
        advance(w);
        moving|=!w.stopped;
    }
    if(!moving && phase==Phase::Running){phase=Phase::Blocked;emit(Cue::Fail);}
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
        if(!a.age && layout[i].kind=="U0197A") explode(i);
        if(!a.age && emitter(layout[i].kind)) laser(i);
        if(a.goal){
            if(!a.age) emit(Cue::Door);
            float t=std::min(1.f,(a.age+1)/30.f);
            objects[i].z=layout[i].z+180*t*t*(3-2*t);
        }
    }
    if(phase!=Phase::Running) return;
    simulate();
}
}
