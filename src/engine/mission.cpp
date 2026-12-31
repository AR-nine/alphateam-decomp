#include "engine/mission.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
namespace engine {
namespace {
constexpr float gravityPerTick=3.f; // vertical world units per tick squared
constexpr float turn=1.57079632679f;
int direction(const Instance& a){return (int(std::round(std::remainder(a.angle*a.az,turn*4)/turn))+4)%4;}
bool arrow(const std::string& k){return k=="U0179" || k=="U0205";}
bool launcher(const std::string& k){
    return k=="U0201" || k=="U0004" || k=="U0186" || k=="U0057" || k=="U0209" || k=="U0027" || k=="U0206";
}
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
bool operatedFromSide(const std::string& k){
    return k=="U0045" || k=="U0175" || k=="OG0019B" || k=="OG0002B" ||
           k=="OG0017B" || terminal(k) || emitter(k);
}
bool contact(const std::string& k){
    return k=="OG0060" || k=="U0209" || terminal(k) || k=="OG0033" || k=="U0033" || k=="U0026" || k=="U0186" ||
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
Mission::Mission(World& w,std::vector<Instance>& list,const Scene* geometry):world(w),objects(list),layout(list),scene(geometry){
    if(scene) floors=scene->platforms(list);
    if(list.size()!=w.count) throw std::runtime_error("Actor count mismatch");
    for(unsigned i=0;i<w.count;++i)
        if(!w.actors[i].locked && list[i].visible && list[i].kind[0]=='U') tools.push_back(i);
    // Cache rest geometry before playback deforms the shared meshes.
    // Keep individual material batches so a projecting plug does not
    // reserve the whole width of its machine.
    if(scene) for(const auto& a:list){
        if(a.kind.empty() || (a.kind[0]!='U' && !operatedFromSide(a.kind)) || solids.count(a.kind)) continue;
        auto model=scene->model(a.kind);
        if(!model) continue;
        auto& parts=solids[a.kind];
        for(const auto& entry:model->batches){
            const auto& vertices=entry.second.vertices;
            if(vertices.empty()) continue;
            Solid b{{1e9f,1e9f,1e9f},{-1e9f,-1e9f,-1e9f}};
            for(auto& v:vertices){
                float p[]={v.x,v.y,v.z};
                for(int k=0;k<3;++k){
                    b.lo[k]=std::min(b.lo[k],p[k]);
                    b.hi[k]=std::max(b.hi[k],p[k]);
                }
            }
            parts.push_back(b);
        }
    }
    collectSurfaces();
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
bool Mission::connect(const std::vector<unsigned>& path){
    if(phase!=Phase::Planning || path.size()<2 || path.size()>12) return false;
    for(size_t j=0;j<path.size();++j){
        unsigned index=path[j];
        if(index>=world.count || !layout[index].visible || std::count(path.begin(),path.end(),index)>1) return false;
        if(j && j+1<path.size() && !world.actors[index].pulley) return false;
    }
    auto type=world.actors[path.front()].outputs & world.actors[path.back()].inputs;
    if(!type || (path.size()>2 && !(type&Actor::Rope))) return false;
    for(unsigned i=0;i<world.linkCount;++i){
        auto& link=world.links[i];
        if(link.size==path.size() && std::equal(path.begin(),path.end(),link.path)){
            link=world.links[--world.linkCount];
            reset();emit(Cue::Click);return true;
        }
    }
    if(world.linkCount>=128) return false;
    auto& link=world.links[world.linkCount++];
    link={};
    link.size=unsigned(path.size());
    link.rope=(type&Actor::Rope)!=0;
    link.belt=(type&Actor::Belt)!=0;
    std::copy(path.begin(),path.end(),link.path);
    reset();emit(Cue::Place);
    return true;
}
bool Mission::reverse(unsigned i){
    if(phase!=Phase::Planning || !available(i)) return false;
    auto& k=layout[i].kind;
    if(!mirror(k) && !launcher(k) && k!="U0074" && k!="U0078" && k!="U0181" &&
       k!="U0071" && k!="U0067" && k!="U0175" && k!="U0045") return false;
    world.actors[i].negative=!world.actors[i].negative;
    reset();
    emit(Cue::Rotate);
    return true;
}
bool Mission::store(unsigned i){
    if(phase!=Phase::Planning || !available(i) || !layout[i].visible) return false;
    layout[i].visible=false;
    world.actors[i].stored=true;
    for(unsigned j=0;j<world.count;++j) if(world.actors[j].parent==i){
        layout[j].visible=false;
        world.actors[j].stored=true;
    }
    if(layout[i].kind=="U0016") collectSurfaces();
    reset();
    emit(Cue::Click);
    return true;
}
bool Mission::hasFloor(float x,float y,float z,unsigned ignore) const {
    for(auto& f:floors) if(std::abs(f.z-z)<1 && f.contains(x,y)) return true;
    // Only horizontal triangles at playable elevations. An enclosing
    // rectangle would also accept holes in a walkway or train deck.
    for(auto& s:surfaces){
        if(s.owner==ignore || s.z>z+1 || s.z<z-10) continue;
        float area=(s.x[1]-s.x[0])*(s.y[2]-s.y[0])-(s.y[1]-s.y[0])*(s.x[2]-s.x[0]);
        if(std::abs(area)<.001f) continue;
        bool inside=true;
        for(int k=0;k<3;++k){
            int j=(k+1)%3;
            float dx=s.x[j]-s.x[k],dy=s.y[j]-s.y[k];
            float cross=dx*(y-s.y[k])-dy*(x-s.x[k]);
            if((area>0?cross:-cross)<-.01f*std::hypot(dx,dy)){inside=false;break;}
        }
        if(inside) return true;
    }
    return false;
}
bool Mission::obstructed(unsigned i,const Instance& item) const {
    auto source=solids.find(item.kind);
    if(source==solids.end()) return false;
    auto transform=[](const Solid& part,const Matrix& m){
        Solid b{};
        for(int k=0;k<3;++k){
            b.lo[k]=b.hi[k]=m[12+k];
            for(int axis=0;axis<3;++axis){
                float a=m[4*axis+k]*part.lo[axis],c=m[4*axis+k]*part.hi[axis];
                b.lo[k]+=std::min(a,c);
                b.hi[k]+=std::max(a,c);
            }
        }
        return b;
    };
    auto overlaps=[](const Solid& a,const Solid& b){
        // Permit touching surfaces, decals and sub-unit FIN rounding.
        for(int k=0;k<3;++k)
            if(std::min(a.hi[k],b.hi[k])-std::max(a.lo[k],b.lo[k])<=1.f) return false;
        return true;
    };
    const auto pose=item.matrix();
    for(unsigned j=0;j<layout.size();++j){
        auto& other=layout[j];
        if(j==i || !other.visible || other.kind[0]!='U' || world.actors[j].parent==i || world.actors[i].parent==j) continue;
        auto target=solids.find(other.kind);
        if(target==solids.end()) continue;
        auto matrix=other.matrix();
        for(auto& a:source->second){
            auto placed=transform(a,pose);
            for(auto& b:target->second)
                if(overlaps(placed,transform(b,matrix))) return true;
        }
    }
    return false;
}
bool Mission::canPlace(unsigned i,float x,float y,float z) const {
    if(phase!=Phase::Planning || !available(i) || !std::isfinite(x+y+z)) return false;
    // Keep native gadget sockets even where the environment lacks a box.
    bool supported=!scene || (std::any_of(layers.begin(),layers.end(),[z](float h){
        return std::abs(h-z)<1;
    }) && hasFloor(x,y,z,i));
    if(!supported){
        for(auto id:tools){
            auto& slot=world.actors[id];
            if(std::abs(slot.z-z)<1 && std::hypot(slot.x-x,slot.y-y)<1){supported=true;break;}
        }
        if(!supported) return false;
    }
    for(unsigned j=0;j<world.count;++j){
        const auto& other=layout[j];
        if(i==j || world.actors[j].parent==i || !other.visible || other.kind[0]=='E' || other.kind.rfind("CU",0)==0) continue;
        // A demolition charge fits against a breakable face. Keep its
        // center clear of the block and retain full spacing for other pairs.
        float clearance=layout[i].kind=="U0197A" && breakable(other.kind)?30.f:38.f;
        if(std::abs(other.z-z)<32 && std::hypot(other.x-x,other.y-y)<clearance) return false;
    }
    auto candidate=layout[i];
    candidate.x=x;candidate.y=y;candidate.z=z;
    return !obstructed(i,candidate);
}
bool Mission::place(unsigned i,float x,float y,float z){
    if(!canPlace(i,x,y,z)) return false;
    auto& item=layout[i];
    for(unsigned j=0;j<world.count;++j) if(world.actors[j].parent==i){
        auto& child=layout[j];
        child.x+=x-item.x;child.y+=y-item.y;child.z+=z-item.z;
        // Placing the rocker seats the rider at the loaded socket. Some
        // stock layouts serialize a fully tilted arm below its own base.
        if(item.kind=="U0206" && child.kind.rfind("T001",0)==0 && child.z<z){
            float dx=child.x-x,dy=child.y-y,d=std::hypot(dx,dy);
            if(d>0){
                child.x=x+65.101f*dx/d;
                child.y=y+65.101f*dy/d;
                child.z=z+17.582f;
                // Only the original tilted passenger uses the rocker axis.
                // A passenger already turned in inventory carries a Z yaw.
                if(std::abs(child.az)<.001f) child.angle=.471f;
            }
        }
        child.visible=!world.actors[j].invisible;
        world.actors[j].stored=false;
    }
    item.x=x;item.y=y;item.z=z;item.visible=true;
    world.actors[i].stored=false;
    if(item.kind=="U0016") collectSurfaces();
    reset();
    emit(Cue::Place);
    return true;
}
bool Mission::sideControl(unsigned i) const {
    return i<layout.size() && operatedFromSide(layout[i].kind);
}
bool Mission::editable(unsigned i) const {
    if(i>=world.count) return false;
    auto& k=layout[i].kind;
    return k=="OG0004" || available(i);
}
bool Mission::select(unsigned i,unsigned quarters){
    if(phase!=Phase::Planning || !editable(i) || quarters<1 || quarters>3) return false;
    if(layout[i].kind=="OG0004"){
        world.actors[i].pending=true;
        emit(Cue::Click);
    } else {
        auto& a=layout[i];
        auto next=a;
        next.angle=turn*((direction(a)+quarters)%4);
        next.ax=next.ay=0;next.az=1;
        if(a.visible && obstructed(i,next)) return false;
        for(unsigned j=0;j<world.count;++j) if(world.actors[j].parent==i){
            auto& child=layout[j];
            float x=child.x-a.x,y=child.y-a.y;
            for(unsigned n=0;n<quarters;++n){
                float old=x;x=y;y=-old;
            }
            child.x=a.x+x;child.y=a.y+y;
            child.angle=turn*((direction(child)+quarters)%4);
            child.ax=child.ay=0;child.az=1;objects[j]=child;
        }
        a=next;
        emit(Cue::Rotate);
    }
    return true;
}
void Mission::apply(const World& plan){
    if(phase!=Phase::Planning) return;
    std::vector<std::pair<unsigned,Bytes>> aliases;
    auto hasName=[](const World& w,Bytes id){
        if(!id) return false;
        std::string name(reinterpret_cast<const char*>(id.data),id.size);
        for(unsigned j=0;j<w.count;++j) if(hal::equal(w.actors[j].name,name.c_str())) return true;
        return false;
    };
    std::vector<bool> used(plan.count);
    for(unsigned i=0;i<world.count;++i){
        bool passenger=world.actors[i].parent<world.count && layout[i].kind[0]=='T';
        unsigned parent=world.actors[i].parent;
        bool carried=parent<world.count && layout[parent].kind[0]=='U' && !world.actors[parent].locked;
        if(!passenger && ((world.actors[i].locked && !carried) || layout[i].kind[0]!='U')) continue;
        unsigned same=0,other=0,only=0;
        bool renamed=!hasName(plan,world.actors[i].name);
        for(unsigned j=0;j<world.count;++j)
            if(layout[j].kind==layout[i].kind && (!renamed || !hasName(plan,world.actors[j].name))) ++same;
        for(unsigned j=0;j<plan.count;++j){
            if(hal::equal(plan.actors[j].kind,layout[i].kind.c_str()) && (!renamed || !hasName(world,plan.actors[j].name))){++other;only=j;}
            auto name=plan.actors[j].name;
            std::string key(reinterpret_cast<const char*>(name.data),name.size);
            if(!name || !hal::equal(world.actors[i].name,key.c_str())) continue;
            Instance replacement(plan.actors[j]);
            if(replacement.kind==layout[i].kind){
                objects[i]=layout[i]=replacement;
                world.actors[i].negative=plan.actors[j].negative;
                world.actors[i].stored=false;
                other=0;
                break;
            }
        }
        // Re-saved groups can rename repeated devices. Pair by closest pivot,
        // reserving each solution object once. Resolve wires after pairing.
        if(renamed && same==other && same>1 && (layout[i].kind=="U0206" || layout[i].kind=="U0038" || layout[i].kind=="U0074")){
            float best=1e9f;
            for(unsigned j=0;j<plan.count;++j){
                auto& candidate=plan.actors[j];
                if(used[j] || hasName(world,candidate.name) || !hal::equal(candidate.kind,layout[i].kind.c_str())) continue;
                float distance=std::hypot(layout[i].x-candidate.x,layout[i].y-candidate.y);
                if(distance<best){best=distance;only=j;}
            }
            if(best<1e9f){used[only]=true;same=other=1;}
        }
        if(same==1 && other==1){
            if(renamed) aliases.emplace_back(i,plan.actors[only].name);
            layout[i]=objects[i]=Instance(plan.actors[only]);
            world.actors[i].negative=plan.actors[only].negative;
            world.actors[i].stored=false;
        }
    }
    // Route names belong to the saved layout. Restore original IDs before
    // the caller releases the solution buffer.
    for(auto& [i,name]:aliases) std::swap(world.actors[i].name,name);
    world.wire(plan);
    collectSurfaces();
    for(auto& [i,name]:aliases) std::swap(world.actors[i].name,name);
}
void Mission::collide(Walker& w){
    w.stopped=true;
    if(objects[w.id].kind.rfind("T001",0)!=0) return;
    float sign=w.heading<2?-1.f:1.f;
    collisions.push_back({w.id,world.ticks,w.heading%2?sign:0,w.heading%2?0:sign});
}
void Mission::beginFall(unsigned id,float dx,float dy){
    auto& a=objects[id];
    Fall f{id,world.ticks,dx,dy};
    for(auto& [s,medium]:hazards){
        if(s.z>=a.z || s.z<a.z-2000 || (f.contact && s.z<=f.surface)) continue;
        unsigned tick=1;
        for(;tick<190;++tick){
            float t=float(tick)/dropTicks;
            if(a.z+26*t-202*t*t<=s.z) break;
        }
        float t=std::min(1.f,float(tick)/dropTicks),d=42*t*(2-t);
        float x=a.x+dx*d,y=a.y+dy*d;
        bool pos=false,neg=false;
        for(int i=0;i<3;++i){
            int j=(i+1)%3;
            float cross=(s.x[j]-s.x[i])*(y-s.y[i])-(s.y[j]-s.y[i])*(x-s.x[i]);
            pos|=cross>.01f;neg|=cross<-.01f;
        }
        if(pos==neg) continue;
        f.surface=s.z;f.contact=tick;f.medium=medium;
    }
    falls.push_back(f);
}
unsigned Mission::failureDelay() const {
    unsigned delay=65;
    for(auto& f:falls) if(f.contact) delay=std::max(delay,f.contact+56);
    return delay;
}
Instance Mission::displayed(unsigned id) const {
    auto o=objects[id];
    for(auto& hit:collisions) if(hit.id==id){
        unsigned age=world.ticks-hit.start;
        float recoil=std::min(1.f,age/9.f)*12;
        o.x-=hit.dx*recoil;o.y-=hit.dy*recoil;
        o.playback={Motion::Impact,age};
        return o;
    }
    for(auto& f:falls) if(f.id==id){
        unsigned age=world.ticks-f.start;
        float t=std::min(1.f,float(age)/dropTicks);
        float travel=42*t*(2-t);
        o.x+=travel*f.dx;o.y+=travel*f.dy;
        float gravity=float(age)/dropTicks;
        o.z+=26*gravity-202*gravity*gravity;
        if(f.contact && age>=f.contact){
            unsigned elapsed=age-f.contact;
            float sink=std::min(1.f,elapsed/48.f);
            o.z=f.surface-80*sink*sink;
            o.playback={f.medium,elapsed};
            o.visible=o.visible && elapsed<48;
            return o;
        }
        o.visible=o.visible && age<(f.contact?f.contact:dropTicks);
        o.playback=age<24?Playback{Motion::LoseBalance,age}:Playback{Motion::Fall,age-24};
        return o;
    }
    for(auto [actor,start]:shocks) if(actor==id){
        o.playback={Motion::Zap,world.ticks-start};
        return o;
    }
    // A fuse belongs to the compound device, even if the passenger has no
    // path of its own. A rope cut is triggered by the specialist's signal.
    unsigned parent=world.actors[id].parent;
    if(o.kind=="T0015" && parent<world.count && layout[parent].kind=="U0022" &&
       world.actors[parent].active && world.actors[parent].age<24 && o.playback.motion==Motion::Rest)
        o.playback={Motion::Gadget,world.actors[parent].age*100u/23};
    if(o.kind=="T0016" && world.actors[id].active && world.actors[id].age<20 &&
       world.actors[id].target && o.playback.motion==Motion::Rest)
        o.playback={Motion::Gadget,world.actors[id].age*100u/19};
    if(o.playback.motion==Motion::Rest && (o.kind.rfind("T001",0)==0 || o.kind=="T0001"))
        o.playback={Motion::Idle,world.ticks};
    return o;
}
void Mission::reset(){
    phase=Phase::Planning;
    walkers.clear();prisoners.clear();falls.clear();collisions.clear();shocks.clear();
    bursts.clear();beams.clear();impacts.clear();bombs.clear();
    events=0;remote.fill(false);operatorId.fill(512);
    objects=layout;
    world.solved=false;
    for(unsigned j=0;j<world.linkCount;++j){
        auto& l=world.links[j];
        l.progress=l.delay=0;l.speed=0;
    }
    for(unsigned i=0;i<world.count;++i){
        auto& a=world.actors[i];
        a.pending=a.active=false;
        a.age=a.received=0;
    }
}
void Mission::collectSurfaces(){
    surfaces.clear();walls.clear();hazards.clear();layers.clear();
    for(auto& floor:floors) layers.push_back(floor.z);
    for(auto id:tools) layers.push_back(world.actors[id].z);
    for(auto& o:layout) if(o.visible){
        if(o.kind=="U0016") layers.push_back(o.z+144);
        if(o.kind=="OG0049") layers.push_back(o.z+216);
        if(o.kind=="OG0063") layers.push_back(o.z);
    }
    if(!scene) return;
    for(auto& item:layout){
        if(!item.visible || (item.kind[0]!='E' && item.kind!="U0016" && item.kind!="OG0063" && item.kind!="OG0049")) continue;
        auto model=scene->model(item.kind);
        if(!model) continue;
        auto m=item.matrix();
        for(auto& entry:model->batches){
            auto& name=entry.first.first;
            if(entry.second.hazard==Motion::Rest && (name.find("WATER")!=name.npos || name.find("LAVA")!=name.npos ||
               name.find("GOO")!=name.npos || name.find("STARFIELD")!=name.npos)) continue;
            auto& v=entry.second.vertices;
            for(size_t j=0;j+2<v.size();j+=3){
                Surface s{};Wall face{};
                s.owner=unsigned(&item-layout.data());
                bool flat=true;
                for(int i=0;i<3;++i){
                    auto& p=v[j+i];
                    auto coord=[&](int k){return m[k]*p.x+m[k+4]*p.y+m[k+8]*p.z+m[k+12];};
                    face[i]={coord(0),coord(1),coord(2)};
                    s.x[i]=coord(0);s.y[i]=coord(1);
                    if(!i) s.z=coord(2);
                    else if(std::abs(s.z-coord(2))>.1f) flat=false;
                }
                if(entry.second.hazard!=Motion::Rest){
                    if(flat) hazards.emplace_back(s,entry.second.hazard);
                    continue;
                }
                if(flat){
                    surfaces.push_back(s);
                    // A FIN-only tread can be absent from every DDEnv box.
                    float z=36.f*std::round(s.z/36.f);
                    if(std::abs(z-s.z)<1 && item.kind[0]=='E') layers.push_back(z);
                }else walls.push_back(face);
            }
        }
    }
    std::sort(layers.begin(),layers.end());
    layers.erase(std::unique(layers.begin(),layers.end()),layers.end());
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
                float reach=(spring(a.kind) || a.kind=="U0188" || a.kind=="U0186" || a.kind=="U0209")?432:((a.kind=="U0164" || b.kind=="U0164")?180:76);
                // A seesaw pivot is 60 units from the end struck by a jumper.
                bool rocker=b.kind=="U0206" || b.kind=="U0027";
                float delta=along(a,b,d,rocker && (spring(a.kind) || arrow(a.kind) || a.kind=="U0188")?66:18);
                if(delta<=1 || delta>=best) continue;
                auto parent=world.actors[i].parent;
                if(parent<world.count && layout[parent].kind=="U0186") reach=432;
                if(a.kind=="U0004" || (parent<world.count && layout[parent].kind=="U0004"))
                    reach=720;
                // Short hops clear tiles inside the takeoff footprint.
                if(a.kind=="U0177" && arrow(b.kind) && delta<=50 && std::abs(b.z-a.z)<20){
                    bool landing=false;
                    for(auto& tile:layout){
                        if(!tile.visible || !arrow(tile.kind) || std::abs(tile.z-a.z)>72) continue;
                        float distance=along(a,tile,d,18);
                        if(distance>delta && distance<480) landing=true;
                    }
                    if(landing) continue;
                }
                // Low switch beyond a short tile can be reached on a running jump.
                if(a.kind=="U0177" && arrow(b.kind) && delta<=90){
                    bool beyond=false;
                    for(auto& lever:layout) if(lever.visible && lever.kind=="U0045" && std::abs(lever.z-a.z)<40){
                        float dist=along(a,lever,d,18);
                        if(dist>delta && dist<=520) beyond=true;
                    }
                    if(beyond) continue;
                }
                if(b.z-a.z>reach && b.z-a.z<=180){
                    for(auto& ladder:layout){
                        if((ladder.kind!="OG0040" && ladder.kind!="OG0042") || !ladder.visible || std::abs(ladder.z-a.z)>18) continue;
                        float t=along(a,ladder,d,20);
                        if(t>0 && t<delta){reach=180;break;}
                    }
                }
                if(a.kind=="U0177" && b.z<a.z-60 && delta<360 && (b.kind=="U0023" || b.kind=="U0177" || arrow(b.kind))){
                    bool landing=false;
                    for(auto& pad:layout){
                        if(!pad.visible || !contact(pad.kind) || pad.z<=a.z || pad.z-a.z>reach) continue;
                        float dist=along(a,pad,d,18);
                        if(dist>delta && dist<=640) landing=true;
                    }
                    if(landing) continue;
                }
                if(b.z-a.z>reach || a.z-b.z>std::max(reach,arrow(b.kind) || rocker?216.f:180.f)) continue;
                if(delta>1 && delta<best){edges[i][d]=j;best=delta;}
            }
        }
    }
}
// A compound payload travels independently of the agent that released it.
void Mission::launch(unsigned id){
    auto& src=layout[id];
    int heading=direction(src);
    bool drop=src.kind=="U0075",cannon=src.kind=="U0038";
    if(!drop && !cannon){
        bool loaded=false;
        for(unsigned i=0;i<world.count;++i) if(world.actors[i].parent==id &&
            (layout[i].kind=="U0196" || layout[i].kind=="U0199")){
            loaded=true;
            heading=direction(layout[i]);
            if(layout[i].kind=="U0199") heading^=2;
        }
        if(!loaded) return;
    }
    unsigned hit=world.count;
    float best=1200;
    for(unsigned i=0;i<world.count;++i){
        auto& b=layout[i];
        if(i==id || !objects[i].visible) continue;
        if(b.kind!="U0206" && b.kind!="U0027" && b.kind!="U0175" && b.kind!="U0198" &&
           b.kind!="OG0019B" && b.kind!="U0004" && b.kind!="U0197B" && b.kind!="U0045" && !breakable(b.kind)) continue;
        if(drop && std::hypot(src.x-b.x,src.y-b.y)>66) continue;
        float distance=drop?src.z-b.z:along(src,b,heading,44);
        if(!drop && std::abs(src.z-b.z)> (cannon?360.f:108.f)) continue;
        if(distance>10 && distance<best){best=distance;hit=i;}
    }
    if(hit<world.count) impacts.push_back({hit,1+unsigned(best/18)});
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
            if(!mirror(b.kind) && b.kind!="OG0018B" && b.kind!="U0166" && b.kind!="U0209" && !breakable(b.kind)) continue;
            if(vertical){
                if(b.kind!="U0132" || std::hypot(b.x-layout[i].x,b.y-layout[i].y)>68) continue;
                float diff=(b.z-layout[i].z)*vertical;
                if(diff>1 && diff<best){hit=j;best=diff;}
                continue;
            }
            float t=along(layout[i],b,d,b.kind=="U0209"?96:(b.kind=="OG0038"?21:32));
            if(t>1 && t<best && std::abs(b.z-layout[i].z)<(b.kind=="U0209" || b.kind=="U0075"?160:80)){hit=j;best=t;}
        }
        // Fuses are side contacts on a ray. They do not absorb the beam.
        if(!vertical) for(unsigned j=0;j<world.count;++j){
            auto& fuse=layout[j];
            if(!objects[j].visible || (fuse.kind!="U0038" && fuse.kind!="U0075" &&
               fuse.kind!="U0199" && fuse.kind!="U0022" && fuse.kind!="U0197A")) continue;
            float t=along(layout[i],fuse,d,fuse.kind=="U0038"?55:44);
            if(t<=1 || t>best || std::abs(layout[i].z-fuse.z)>(fuse.kind=="U0075"?160:80)) continue;
            unsigned target=fuse.kind=="U0199"?world.actors[j].parent:j;
            if(target<world.count) world.actors[target].pending=true;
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
        remote[hit]=true;
        if(!mirror(layout[hit].kind)) break;
        if(layout[hit].kind=="U0132"){
            if(vertical){
                d=(direction(layout[hit])+2)%4;
                vertical=0;
            } else vertical=world.actors[hit].negative?-1:1;
        } else d^=((direction(layout[hit])%2)!=world.actors[hit].negative)?3:1;
        i=hit;
    }
}
// Clip a level walking segment to the oriented DDEnv boxes. Merge touching
// intervals so seams never stop an agent, but even sub-tick gaps do.
float Mission::supportedWalk(const Instance& a,const Instance& b) const {
    if((floors.empty() && surfaces.empty()) || std::abs(a.z-b.z)>.01f) return 1;
    std::vector<std::pair<float,float>> spans;
    for(auto& f:floors){
        if(std::abs(a.z-f.z)>1) continue;
        float lo=0,hi=1;
        auto clip=[&](float ux,float uy,float half){
            float x=(a.x-f.x)*ux+(a.y-f.y)*uy;
            float dx=(b.x-a.x)*ux+(b.y-a.y)*uy;
            half+=.01f; // rounding in FIN orientation axes
            if(std::abs(dx)<1e-6f) return std::abs(x)<=half;
            float t0=(-half-x)/dx,t1=(half-x)/dx;
            lo=std::max(lo,std::min(t0,t1));
            hi=std::min(hi,std::max(t0,t1));
            return lo<=hi;
        };
        if(clip(f.ux,f.uy,f.width) && clip(f.vx,f.vy,f.depth))
            spans.emplace_back(lo,hi);
    }
    // Some DDEnv boxes leave seams or omit the top of a raised platform.
    // Intersect with each coplanar FIN face, never its enclosing rectangle.
    for(auto& s:surfaces){
        if(s.z>a.z+1 || s.z<a.z-10) continue; // shallow grating inset
        float area=(s.x[1]-s.x[0])*(s.y[2]-s.y[0])-(s.y[1]-s.y[0])*(s.x[2]-s.x[0]);
        if(std::abs(area)<.001f) continue;
        float lo=0,hi=1;
        for(int i=0;i<3 && lo<=hi;++i){
            int j=(i+1)%3;
            float x=s.x[j]-s.x[i],y=s.y[j]-s.y[i];
            float side=area>0?1.f:-1.f;
            float u=side*(x*(a.y-s.y[i])-y*(a.x-s.x[i]))+.01f*std::hypot(x,y);
            float v=side*(x*(b.y-a.y)-y*(b.x-a.x));
            if(v>0) lo=std::max(lo,-u/v);
            else if(v<0) hi=std::min(hi,-u/v);
            else if(u<0) hi=-1;
        }
        if(lo<=hi) spans.emplace_back(lo,hi);
    }
    std::sort(spans.begin(),spans.end());
    // A span starting after the feet cannot bridge an unsupported start.
    if(spans.empty() || spans.front().first>0) return 0;
    float end=0;
    for(auto [lo,hi]:spans){
        if(lo>end){
            // The train roof consists of separate cars with short couplings.
            // Bridge only those seams, never open space beside the train.
            float x=a.x+(b.x-a.x)*(lo+end)*.5f,y=a.y+(b.y-a.y)*(lo+end)*.5f;
            bool coupling=false;
            if((lo-end)*std::hypot(b.x-a.x,b.y-a.y)<=31){
                for(auto& car:layout){
                    if(car.kind!="OG0049" || !car.visible || std::abs(car.z+216-a.z)>1) continue;
                    float dx=x-car.x,dy=y-car.y;
                    if(direction(car)%2) std::swap(dx,dy);
                    if(std::abs(dx)<=60 && std::abs(dy)<=825) coupling=true;
                }
            }
            if(!coupling) break;
        }
        end=std::max(end,hi);
    }
    return end;
}
float Mission::wallDistance(const Instance& a,const Instance& b,float fraction) const {
    // Intersect the horizontal torso path with vertical FIN faces.
    float dx=b.x-a.x,dy=b.y-a.y;
    float first=2;
    for(auto& wall:walls){
        float z=a.z+28;
        float x[2]{},y[2]{};
        int count=0;
        for(int i=0;i<3;++i){
            int j=(i+1)%3;
            if((wall[i][2]>z)==(wall[j][2]>z)) continue;
            float t=(z-wall[i][2])/(wall[j][2]-wall[i][2]);
            x[count]=wall[i][0]+t*(wall[j][0]-wall[i][0])-a.x;
            y[count]=wall[i][1]+t*(wall[j][1]-wall[i][1])-a.y;
            ++count;
        }
        if(count!=2) continue;
        float det=dx*(y[1]-y[0])-dy*(x[1]-x[0]);
        if(std::abs(det)<.001f) continue;
        float s=(x[0]*y[1]-y[0]*x[1])/det,r=(x[0]*dy-y[0]*dx)/det;
        if(s>0 && s<=fraction+.001f && r>=0 && r<=1) first=std::min(first,s);
    }
    return first;
}
void Mission::aim(Walker& w,unsigned target){
    if(std::getenv("ALPHA_TRACE")) std::printf("%s>%s(%.0f,%.0f)\n",layout[w.id].kind.substr(4).c_str(),target==world.count?"STOP":layout[target].kind.c_str(),objects[w.id].x,objects[w.id].y);
    w.wall=false;w.ladder=w.ramp=-1;w.drops.clear();w.route.clear();
    // A vector need not have a destination actor. Follow it to a nearby
    // exposed edge only when continuous floor geometry proves the drop.
    if(target==world.count && arrow(layout[w.node].kind) && !w.jump &&
       objects[w.id].kind.rfind("T001",0)==0){
        auto& a=objects[w.id];
        Instance probe=a;
        float sign=w.heading<2?-1.f:1.f;
        (w.heading%2?probe.x:probe.y)+=sign*1200;
        float fraction=supportedWalk(a,probe);
        float wall=wallDistance(a,probe,fraction);
        if(wall<=1.001f){
            w.wall=true;
            fraction=std::max(0.f,wall-14.f/1200);
        }
        if(fraction<1){
            w.target=w.node;w.travel=0;w.duration=160;
            w.x=a.x;w.y=a.y;w.z=a.z;
            w.viaX=probe.x;w.viaY=probe.y;w.corner=true;
            w.supported=fraction;w.threshold=false;
            return;
        }
    }
    if(target==world.count || remoteExit(target) || ++w.steps>world.count*4){w.stopped=true;return;}
    auto& a=objects[w.id];auto& b=layout[target];
    w.target=target;w.travel=0;
    w.x=a.x;w.y=a.y;w.z=a.z;
    // Running up the sloped face of the wedge provides a takeoff.
    if(layout[w.node].kind=="U0164" && direction(layout[w.node])==(w.heading^2)){
        w.jump=true;
        emit(Cue::Jump);
    }
    w.supported=w.jump?1.f:supportedWalk(a,b);
    // A spring cannot throw a passenger uphill without horizontal limits.
    constexpr float springReach=640.f;
    if(w.jump && layout[w.node].kind=="U0023" && b.z>a.z){
        float distance=std::hypot(a.x-b.x,a.y-b.y);
        if(distance>springReach) w.supported=springReach/distance;
    }
    // An energized receiver across a gap is the beam's destination,
    // not a second control the operator needs to reach on foot.
    if(w.supported<1 && terminal(b.kind) && world.actors[target].active){
        w.stopped=true;
        return;
    }
    w.corner=false;
    // Only the automatic trip to an already opened exit can turn without
    // a vector. Try a supported right-angle path instead of cutting a corner.
    if(w.supported<1 && world.actors[target].goal && world.actors[target].active){
        for(bool horizontal:{true,false}){
            Instance corner=a;
            if(horizontal) corner.x=b.x; else corner.y=b.y;
            if(supportedWalk(a,corner)==1 && supportedWalk(corner,b)==1 &&
               supportedWalk(b,corner)==1 && supportedWalk(corner,a)==1){
                w.corner=true;w.viaX=corner.x;w.viaY=corner.y;w.supported=1;
                break;
            }
        }
    }
    // A pusher or booster propels its passenger off the edge.
    auto& source=layout[w.node];
    bool pushed=(source.kind=="U0026" && w.heading==direction(source)) ||
                (source.kind=="U0184" && w.heading%2==direction(source)%2);
    if(w.supported<1 && pushed){
        w.jump=true;
        w.supported=1;
        emit(Cue::Jump);
    }
    // A door pivot may sit inside the wall. Stop at its threshold rather
    // than moving the agent's feet beyond the last supported position.
    w.threshold=w.supported<1 && world.actors[target].goal && world.actors[target].active &&
        (1-w.supported)*std::hypot(b.x-a.x,b.y-a.y)<=12;
    if(w.supported<1 && std::getenv("ALPHA_TRACE"))
        std::printf("gap %s to %s (%.0f,%.0f,%.0f) -> (%.0f,%.0f,%.0f) at %.4f\n",
            layout[w.node].kind.c_str(),b.kind.c_str(),a.x,a.y,a.z,b.x,b.y,b.z,w.supported);
    w.distance=w.corner?std::hypot(w.viaX-a.x,w.viaY-a.y):std::hypot(b.x-a.x,b.y-a.y);
    float speed=layout[w.node].kind=="U0181" || layout[w.node].kind=="U0184"?13.f:(w.jump?10.f:7.5f);
    // Keep the departure schedule measured between logical nodes, even
    // when the operator's feet stop short of the switch pivot.
    float timedDistance=operatedFromSide(source.kind) && !w.corner && !w.jump ?
        std::hypot(b.x-source.x,b.y-source.y):w.distance;
    w.duration=std::max(1u,unsigned(std::ceil(timedDistance/speed)));
    if(!w.jump && !w.corner && w.distance>1 && std::abs(b.z-a.z)>76 && std::abs(b.z-a.z)<=180){
        for(auto& ladder:layout){
            if(!ladder.visible || (ladder.kind!="OG0040" && ladder.kind!="OG0042")) continue;
            if(std::abs(ladder.z-std::min(a.z,b.z))>18 &&
               (ladder.kind!="OG0042" || std::abs(ladder.z-std::max(a.z,b.z))>1)) continue;
            float offset=along(a,ladder,w.heading,20);
            if(offset<=0 || offset>=w.distance || along(a,b,w.heading,20)<=0) continue;
            w.ladder=offset/w.distance;
            w.duration+=unsigned(std::ceil(std::abs(b.z-a.z)/4));
            break;
        }
    }
    // Walking cannot climb a high vertical riser by interpolating the
    // target height over the whole lane. Stop at the upper deck's edge.
    if(!w.jump && !w.corner && w.ladder<0 && b.z>a.z+36 && b.kind=="OG0019B" && !pushed &&
       source.kind!="U0164" && b.kind!="U0164" && source.kind!="U0188" &&
       b.kind!="U0188" && w.distance>1 && (!surfaces.empty() || !floors.empty())){
        auto probe=a;
        probe.z=b.z;
        float upper=supportedWalk(b,probe);
        probe=b;
        probe.z=a.z;
        float lower=supportedWalk(a,probe);
        if(upper>0 && upper<1){
            w.supported=std::min(lower,std::max(0.f,1-upper-14.f/w.distance));
            w.wall=lower>=1-upper-.01f;
        }
    }
    if(w.jump || w.corner || w.ladder>=0 || a.z<=b.z+1 || w.distance<=1) return;
    // U0033 is a 380-unit slide and U0164 a 60-unit stair. The actor
    // pivot is at the base, not at the upper entrance of the incline.
    float ramp=b.kind=="U0033"?190.f:b.kind=="U0164"?30.f:0.f;
    if((direction(b)%2)!=(w.heading%2)) ramp=0;

    // Probe each tread at its own height. A lower target alone cannot
    // support a runner beyond the lip. Use the fall animation's 42-unit reach.
    auto from=a,to=b;
    to.z=from.z;
    float edge=supportedWalk(from,to);
    if(ramp && (1-edge)*w.distance<=ramp+1 && a.z-b.z<=(ramp>30?144:72)+1){
        w.ramp=std::max(0.f,1-ramp/w.distance);
        return;
    }
    if(edge<1 && pushed){w.jump=true;emit(Cue::Jump);return;}
    while(edge<1 && from.z>b.z+1){
        float next=std::min(1.f,edge+42.f/w.distance);
        from.x=a.x+(b.x-a.x)*next;
        from.y=a.y+(b.y-a.y)*next;
        float height=from.z;
        bool landed=false;
        do {
            height=std::max(b.z,36.f*std::floor((height-1)/36));
            from.z=to.z=height;
            float span=supportedWalk(from,to);
            if(span<=0) continue;
            landed=true;
            w.drops.push_back({edge,next,height});
            edge=span==1?1:next+span*(1-next);
            break;
        }while(height>b.z);
        if(!landed){
            // A running descent can carry past the stumble animation.
            // Integrate horizontal speed for the time to the lower deck.
            float heightAboveTarget=(w.drops.empty()?a.z:w.drops.back()[2])-b.z;
            float flight=speed*std::sqrt(2*heightAboveTarget/gravityPerTick);
            float touch=std::min(1.f,edge+flight/w.distance);
            from.x=a.x+(b.x-a.x)*touch;from.y=a.y+(b.y-a.y)*touch;
            if(touch>next && supportedWalk(from,to)==1){
                w.drops.push_back({edge,touch,b.z});
                edge=1;
            }
            break;
        }
    }
    if(edge<1 && ladderRoute(w,a,b,world.actors[target].goal && world.actors[target].active)) return;
    if(edge<1 && world.actors[target].goal && world.actors[target].active &&
       std::abs(a.x-b.x)>1 && std::abs(a.y-b.y)>1){
        auto corner=a;
        for(int axis:{0,1}){
            corner.x=axis?a.x:b.x;corner.y=axis?b.y:a.y;
            if(supportedWalk(a,corner)<1) continue;
            w.drops.clear();
            w.corner=true;w.viaX=corner.x;w.viaY=corner.y;w.supported=1;
            w.distance=std::hypot(corner.x-a.x,corner.y-a.y);
            w.duration=std::max(1u,unsigned(std::ceil(w.distance/speed)));
            return;
        }
    }
    w.supported=edge;
    w.threshold=edge<1 && world.actors[target].goal && world.actors[target].active &&
        (1-edge)*w.distance<=12;
}
// Reach an upper landing via a lower walkway. Only automatic exit
// navigation may turn off the vector lane to find a pair of ladders.
bool Mission::ladderRoute(Walker& w,const Instance& a,const Instance& b,bool exiting){
    auto ladder=[](const Instance& p){return p.visible && (p.kind=="OG0040" || p.kind=="OG0042");};
    for(auto& up:layout){
        if(!ladder(up) || std::abs(up.z+(up.kind=="OG0040"?144:72)-b.z)>1) continue;
        if(!exiting && (along(a,up,w.heading,20)<=0 || along(a,b,w.heading,20)<=0)) continue;
        auto top=up;top.z=b.z;
        for(float step=0;step<=40 && supportedWalk(top,b)<1;step+=10){
            float length=std::max(1.f,std::hypot(b.x-up.x,b.y-up.y));
            top.x=up.x+(b.x-up.x)*step/length;
            top.y=up.y+(b.y-up.y)*step/length;
        }
        if(supportedWalk(top,b)<1) continue;
        for(auto& down:layout){
            if(exiting && (!ladder(down) || std::abs(down.z-up.z)>1 ||
               std::abs(down.z+(down.kind=="OG0040"?144:72)-a.z)>1)) continue;
            if(!exiting && &down!=&up) continue;
            std::vector<Walker::Leg> route;
            auto pos=a;
            auto leg=[&](const Instance& to,Motion motion=Motion::Run){
                float distance=std::hypot(to.x-pos.x,to.y-pos.y);
                if(motion==Motion::Run && supportedWalk(pos,to)<1) return false;
                float height=std::abs(to.z-pos.z);
                float vertical=motion==Motion::Fall?std::sqrt(2*height/gravityPerTick):height/4;
                float ticks=std::max(distance/(exiting?10.f:7.5f),vertical);
                if(ticks>0) route.push_back({to.x,to.y,to.z,unsigned(std::ceil(ticks)),motion});
                pos=to;
                return true;
            };
            if(exiting){
                auto lip=down;lip.z=a.z;
                auto bend=lip;bend.y=a.y;
                if(!leg(bend)) continue;
                float reach=supportedWalk(bend,lip);
                float d=std::hypot(lip.x-bend.x,lip.y-bend.y);
                if((1-reach)*d>12) continue;
                if(reach<1){
                    reach=std::max(0.f,reach-.05f/d);
                    lip.x=bend.x+(lip.x-bend.x)*reach;
                    lip.y=bend.y+(lip.y-bend.y)*reach;
                }
                if(!leg(lip)) continue;
                leg(down,Motion::ClimbDown);
            }else{
                auto lip=up;lip.z=a.z;
                float edge=supportedWalk(a,lip);
                if(edge<=0 || edge>=1) continue;
                edge=std::max(0.f,edge-.05f/std::hypot(up.x-a.x,up.y-a.y));
                lip.x=a.x+(up.x-a.x)*edge;lip.y=a.y+(up.y-a.y)*edge;
                if(!leg(lip)) continue;
                float dist=std::hypot(up.x-a.x,up.y-a.y);
                auto land=lip;land.z=up.z;
                land.x+=(up.x-a.x)*42/dist;land.y+=(up.y-a.y)*42/dist;
                if(!hasFloor(land.x,land.y,land.z)) continue;
                leg(land,Motion::Fall);
            }
            auto bend=up;bend.x=pos.x;
            if(exiting){
                // Leave the bottom rung on the side clear of a waiting helper.
                auto side=pos;
                float sign=std::copysign(1.f,up.x-pos.x);
                side.x+=sign*30;
                if(!leg(side)) continue;
                bend.x=side.x;
                // Only widen the lane alongside the control. Both ladder
                // landings may be narrower than the intervening passage.
                for(auto& prop:layout){
                    if(!prop.visible || !operatedFromSide(prop.kind) || std::abs(prop.z-side.z)>1 ||
                       std::abs(prop.x-down.x)>10 || (prop.y-side.y)*(prop.y-up.y)>0) continue;
                    auto near=side,far=side;
                    float forward=std::copysign(1.f,up.y-side.y);
                    near.y=prop.y-forward*reach(prop,0,-forward);
                    far.y=prop.y+forward*reach(prop,0,forward);
                    near.x=far.x=prop.x+sign*reach(prop,sign,0);
                    if((near.y-side.y)*forward<0 || (up.y-far.y)*forward<0) continue;
                    auto back=far;back.x=side.x;
                    auto saved=pos;
                    auto size=route.size();
                    if(!leg(near) || !leg(far) || !leg(back)){
                        pos=saved;route.resize(size);
                    }
                }
                if(!leg(bend)) continue;
            }
            if(!leg(up)) continue;
            leg(top,Motion::ClimbUp);
            if(!leg(b)) continue;
            w.route=std::move(route);
            w.duration=w.route.front().ticks;w.supported=1;w.drops.clear();
            return true;
        }
    }
    return false;
}
// Project the rest geometry onto the operator's approach vector.
float Mission::reach(const Instance& device,float dx,float dy) const {
    auto it=solids.find(device.kind);
    if(it==solids.end()) return device.kind=="U0045"?48.f:0.f;
    auto m=device.matrix();
    float depth=0;
    float x=dx*m[0]+dy*m[1],y=dx*m[4]+dy*m[5];
    for(const auto& part:it->second){
        if(part.hi[2]<10 || part.lo[2]>55) continue;
        depth=std::max(depth,x*(x<0?part.lo[0]:part.hi[0])+y*(y<0?part.lo[1]:part.hi[1]));
    }
    return std::round(depth*100.f)*.01f+10.f*(std::abs(dx)+std::abs(dy));
}
// A through lane at a switch needs a bypass. Route along the two
// outside corners on the supported side, without changing signal timing.
bool Mission::bypass(const Walker& w,float& x,float& y,float t) const {
    const auto& src=layout[w.node];
    if(!operatedFromSide(src.kind) || !scene || !solids.count(src.kind)) return false;
    float dx=src.x-w.x,dy=src.y-w.y,len=std::hypot(dx,dy);
    if(len<1 || len>110) return false;
    // Use the dominant travel axis, including departures from an offset
    // landing or the final bend of a right-angle walkway.
    if(std::abs(dx)>std::abs(dy)){dx=std::copysign(1.f,dx);dy=0;}
    else {dy=std::copysign(1.f,dy);dx=0;}
    len=(src.x-w.x)*dx+(src.y-w.y)*dy;
    float lateral=(w.y-src.y)*dx-(w.x-src.x)*dy;
    float ahead=(x-src.x)*dx+(y-src.y)*dy;
    float side=(y-src.y)*dx-(x-src.x)*dy;
    if(ahead<-len+1 || std::abs(side-lateral)>2*(ahead+len)) return false;
    float far=std::min(ahead,reach(src,dx,dy)+1.f);
    float best=1e9f,ox=0,oy=0;
    for(float sign:{1.f,-1.f}){
        float offset=(reach(src,-dy*sign,dx*sign)-.25f)*sign;
        if(std::abs(layout[w.target].z-w.z)>36) offset+=sign*18;
        float shift=offset-lateral;
        float ax=w.x-dy*shift,ay=w.y+dx*shift;
        float bx=src.x+dx*far-dy*offset,by=src.y+dy*far+dx*offset;
        auto supported=[&](float px,float py){
            // PUZ panel origins can sit on a four-unit stud above a walkway.
            return hasFloor(px,py,w.z) || hasFloor(px,py,w.z-4);
        };
        if(!supported(ax,ay) || !supported(bx,by) ||
           !supported((ax+bx)*.5f,(ay+by)*.5f)) continue;
        float first=std::abs(shift),second=len+far,last=std::hypot(x-bx,y-by);
        float distance=first+second+last;
        if(distance>=best) continue;
        best=distance;
        float u=t*distance;
        if(u<first){ox=w.x-dy*shift*u/first;oy=w.y+dx*shift*u/first;}
        else if(u<first+second){ox=ax+dx*(u-first);oy=ay+dy*(u-first);}
        else {float k=(u-first-second)/std::max(.001f,last);ox=bx+(x-bx)*k;oy=by+(y-by)*k;}
    }
    if(best>=1e9f) return false;
    x=ox;y=oy;return true;
}
// Both collision reservations and rendered positions follow the same route.
// The fourth component is the normalized ladder phase, or -1 while walking.
std::array<float,4> Mission::path(const Walker& w,float t) const {
    auto& b=layout[w.target];
    if(!w.route.empty()){
        auto& leg=w.route.front();
        float z=leg.motion==Motion::Fall?t*t:t;
        return {w.x+(leg.x-w.x)*t,w.y+(leg.y-w.y)*t,w.z+(leg.z-w.z)*z,-1};
    }
    float xy=t,z=w.supported<1?0.f:t,climb=-1;
    if(w.corner) z=0;
    float flight=w.jump && w.supported>0 && w.supported<1?t/w.supported:t;
    if(w.ramp>=0) z=std::max(0.f,(t-w.ramp)/(1-w.ramp));
    float level=w.z;
    for(auto [start,end,height]:w.drops){
        if(t<=start) break;
        float u=std::min(1.f,(t-start)/(end-start));
        level+=(height-level)*u*u;
    }
    if(!w.drops.empty()) z=0;
    if(w.ladder>=0){
        float height=std::abs(b.z-w.z)*7.5f/4;
        float distance=t*(w.distance+height),base=w.ladder*w.distance;
        z=std::clamp((distance-base)/height,0.f,1.f);
        xy=(distance-z*height)/w.distance;
        if(z>0 && z<1) climb=z;
    }
    // The switch node is at the pivot, behind the push plate. Stop at
    // arm's reach on the incoming lane, retaining the authored trigger tick.
    float x=w.corner?w.viaX:b.x,y=w.corner?w.viaY:b.y;
    bool actor=layout[w.id].kind.rfind("T001",0)==0;
    if(actor && !w.corner && w.supported>=1 && operatedFromSide(b.kind)){
        float distance=std::hypot(b.x-w.x,b.y-w.y);
        if(distance>0){
            float gap=reach(b,(w.x-b.x)/distance,(w.y-b.y)/distance);
            float k=std::min(1.f,std::max(48.f,gap+5.f)/distance);
            x+=(w.x-b.x)*k;y+=(w.y-b.y)*k;
        }
    }
    if(!actor || w.jump || w.supported<1 || !bypass(w,x,y,xy)){
        x=w.x+(x-w.x)*xy;y=w.y+(y-w.y)*xy;
    }
    return {x,y,
            level+(b.z-w.z)*z+(w.jump?480*flight*(1-flight):0),climb};
}
bool Mission::lessonReady() const {
    if(world.training<2) return true;
    const char* sinks[]={"","","U0188","U0204","U0027"};
    for(unsigned i=0;i<world.linkCount;++i){
        auto& link=world.links[i];
        if(link.size<2 || layout[link.path[link.size-1]].kind!=sinks[world.training]) continue;
        bool valid=true;
        for(unsigned j=0;j<link.size;++j) valid&=layout[link.path[j]].visible;
        if(valid && (world.training!=4 || (link.rope && link.size>2))) return true;
    }
    return false;
}
void Mission::run(){
    if(phase!=Phase::Planning || !lessonReady()) return;
    reset();build();
    for(unsigned i=0;i<world.count;++i)
        if(layout[i].kind=="OG0020" && !world.actors[i].tag) world.actors[i].pending=true;
    for(unsigned i=0;i<world.count;++i){
        auto parent=world.actors[i].parent;
        bool passenger=parent<world.count && launcher(layout[parent].kind) && layout[i].kind.rfind("T001",0)==0;
        bool specialistActor=layout[i].kind.size()==5 && layout[i].kind.rfind("T001",0)==0 &&
                             layout[i].kind[4]>='1' && layout[i].kind[4]<='6';
        if(!passenger && !specialistActor && !world.actors[i].solver && !world.actors[i].mobile) continue;
        if(!layout[i].visible) continue;
        if(parent<world.count && layout[parent].kind=="OG0048"){
            prisoners.push_back(i);
            continue;
        }
        auto& w=walkers.emplace_back(i,direction(layout[i]));
        if(passenger) w.carrier=parent;
        else aim(w,edges[i][w.heading]);
    }
    phase=walkers.empty() && prisoners.empty()?Phase::Blocked:Phase::Running;
    if(phase==Phase::Blocked) emit(Cue::Fail);
}
void Mission::advance(Walker& w){
    auto& a=objects[w.id];
    auto& b=layout[w.target];
    if(w.carrier<world.count){
        unsigned id=w.carrier;
        auto& device=layout[id].kind;
        bool personal=(device=="U0004" && a.kind=="T0011") || (device=="U0186" && a.kind=="T0012") ||
                      (device=="U0057" && a.kind=="T0013") || (device=="U0201" && a.kind=="T0014");
        if(device=="U0027") a.playback={Motion::Ride,world.ticks};
        if(personal && world.actors[id].active) a.playback={Motion::Gadget,std::min(100u,unsigned(world.actors[id].age)*5)};
        w.launch=device=="U0027"?Motion::Launch:personal?Motion::Gadget:Motion::Jump;
        if(layout[id].kind=="U0057" && world.actors[id].active){
            auto& bomb=objects[id];
            for(auto& r:bombs) if(r.id==id){
                a.x=bomb.x+layout[w.id].x-layout[id].x;
                a.y=bomb.y+layout[w.id].y-layout[id].y;
                a.z=bomb.z+layout[w.id].z-layout[id].z;
                const auto& panel=layout[r.hit];
                if(operatedFromSide(panel.kind)){
                    float dx=r.x-panel.x,dy=r.y-panel.y,d=std::hypot(dx,dy);
                    if(d>0){
                        dx/=d;dy/=d;
                        float gap=reach(panel,dx,dy)+4.f-(a.x-panel.x)*dx-(a.y-panel.y)*dy;
                        if(gap>0){a.x+=gap*dx;a.y+=gap*dy;}
                    }
                }
                return;
            }
            if(!bomb.visible){
                // Release the rider at impact, retaining forward momentum.
                unsigned next=world.count;
                float nearest=1e9f;
                w.heading=direction(bomb);
                for(unsigned i=0;i<world.count;++i){
                    auto& o=objects[i];
                    if(!contact(o.kind) || !o.visible || std::abs(o.z-bomb.z)>76) continue;
                    float distance=along(bomb,o,w.heading,18);
                    if(distance>1 && distance<nearest){nearest=distance;next=i;}
                }
                w.carrier=512;w.jump=true;w.stalled=0;
                aim(w,next);return;
            }
        }
        if(!world.actors[id].active || world.actors[id].age<6){
            if(++w.stalled>=480) w.stopped=true;
            return;
        }
        w.carrier=512;w.stalled=0;w.jump=layout[id].kind!="U0057";
        unsigned next=edges[w.id][w.heading];
        if(next==world.count || next==id) next=edges[id][w.heading];
        // A rocker throws its rider over a nearby floor arrow, onto the
        // next rocker if it is in the same lane and within flight range.
        if(layout[id].kind=="U0027" && next<world.count && arrow(layout[next].kind) &&
           along(a,layout[next],w.heading,18)>0 && along(a,layout[next],w.heading,18)<=220 && direction(layout[next])==(w.heading^2)){
            float best=1440;
            for(unsigned j=0;j<world.count;++j){
                auto& pad=layout[j];
                if(pad.kind!="U0027" || !pad.visible || std::abs(pad.z-a.z)>72) continue;
                float dist=along(a,pad,w.heading,18);
                if(dist>220 && dist<best){best=dist;next=j;}
            }
        }
        if(next==world.count && layout[id].kind=="U0209"){
            float best=130;
            for(unsigned j=0;j<world.count;++j){
                auto& pad=layout[j];
                if(pad.kind!="U0027" || !pad.visible || pad.z>a.z) continue;
                float dist=std::hypot(pad.x-a.x,pad.y-a.y);
                if(dist<best){best=dist;next=j;}
            }
        }
        if(next==world.count && world.actors[w.id].solver){
            w.waiting=true;return;
        }
        aim(w,next);
        return;
    }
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
        if(a.kind=="T0016" && b.kind=="U0078") a.playback={Motion::Gadget,(15-w.wait)*100/14};
        if(--w.wait==0){
            bool assigned=!prisoners.empty();
            for(auto& agent:walkers) assigned|=world.actors[agent.id].solver;
            for(unsigned i=0;i<world.count;++i){
                if((world.actors[w.id].solver || !assigned) && world.actors[i].goal && world.actors[i].active){
                    aim(w,i);return;
                }
            }
            // Follow the same row of wall switches when the approach ends
            // at a panel and there is another unpressed control on that wall.
            if(b.kind=="OG0019B" && world.actors[w.id].solver && !world.solved){
                for(int side:{(w.heading+1)%4,(w.heading+3)%4}){
                    auto j=edges[w.node][side];
                    if(j==world.count || layout[j].kind!=b.kind || world.actors[j].active ||
                       direction(layout[j])!=direction(b) || std::abs(layout[j].z-b.z)>10) continue;
                    bool reserved=false;
                    for(auto& peer:walkers)
                        if(!peer.stopped && peer.id!=w.id && peer.target==j) reserved=true;
                    if(!reserved && supportedWalk(a,layout[j])==1){w.heading=side;aim(w,j);return;}
                }
            }
            if(b.kind=="OG0002B"){w.stopped=true;return;}
            if(edges[w.node][w.heading]==world.count && (b.kind=="U0045" || b.kind=="U0175") &&
               edges[w.node][w.heading^2]!=world.count){
                auto& back=layout[edges[w.node][w.heading^2]];
                if(supportedWalk(a,back)<1){w.stopped=true;return;}
                w.heading^=2;
            }
            if(world.actors[w.id].solver && edges[w.node][w.heading]==world.count){
                w.waiting=true;w.stalled=0;
            } else aim(w,edges[w.node][w.heading]);
        }
        return;
    }
    bool goal=world.actors[w.target].goal;
    if(goal && world.actors[w.target].age<29) return;
    if(layout[w.node].kind=="U0188" && b.z>w.z+76 && world.actors[w.node].inputs){
        if(!world.actors[w.node].active || world.actors[w.node].age<24){
            a.z=objects[w.node].z;
            if(++w.liftWait>360) w.stopped=true;
            return;
        }
        w.z=objects[w.node].z;
    }
    float t=float(++w.travel)/w.duration;
    if(t>w.supported){
        a.playback={};
        if(w.threshold && goal && open() && prisoners.empty()){phase=Phase::Complete;emit(Cue::Victory);}
        else if(w.wall) collide(w);
        else if(a.kind.rfind("T001",0)==0){
            float dx=(w.corner?w.viaX:b.x)-w.x,dy=(w.corner?w.viaY:b.y)-w.y;
            float length=std::max(1.f,std::hypot(dx,dy));
            beginFall(w.id,dx/length,dy/length);
        }
        w.stopped=true;
        return;
    }
    auto position=path(w,t);
    a.playback={Motion::Run,world.ticks};
    if(position[3]>=0) a.playback={b.z>w.z?Motion::ClimbUp:Motion::ClimbDown,unsigned(100*position[3])};
    else if(w.jump){
        unsigned frames=w.launch==Motion::Gadget?100:w.launch==Motion::Launch?15:23;
        a.playback={w.launch,unsigned(frames*t)};
    }else if(w.landing){
        a.playback={Motion::Land,(8-w.landing)*23/7};
        --w.landing;
    }else if(layout[w.node].kind=="U0181" || layout[w.node].kind=="U0184")
        a.playback={Motion::Turbo,w.travel};
    float x=w.corner?w.viaX:b.x,y=w.corner?w.viaY:b.y;
    if(!w.route.empty()){
        auto& leg=w.route.front();
        x=leg.x;y=leg.y;
        if(leg.motion==Motion::Fall){
            a.playback={Motion::Fall,w.travel};
            if(w.travel==w.duration) w.landing=7;
        }else if(leg.motion!=Motion::Run) a.playback={leg.motion,unsigned(100*t)};
    }
    float desired=std::atan2(w.x-x,w.y-y);
    float yaw=a.angle*a.az;
    a.angle=yaw+std::clamp(std::remainder(desired-yaw,4*turn),-.27f,.27f);
    a.ax=a.ay=0;a.az=1;
    a.x=position[0];a.y=position[1];a.z=position[2];
    bool falling=!w.route.empty() && w.route.front().motion==Motion::Fall;
    for(auto [start,end,height]:w.drops){
        if(t<=start) break;
        if(t<end){
            falling=true;
            a.playback={Motion::Fall,unsigned((t-start)*w.duration)};
        }else if(t-1.f/w.duration<end){
            a.playback={Motion::Land,0};w.landing=7;
        }
    }
    if(!w.jump && !falling && world.ticks%12==0) emit(Cue::Step);
    if(w.travel<w.duration) return;
    if(!w.route.empty()){
        w.route.erase(w.route.begin());
        if(!w.route.empty()){
            w.travel=0;w.duration=w.route.front().ticks;
            w.x=a.x;w.y=a.y;w.z=a.z;
            return;
        }
    }
    if(w.corner){aim(w,w.target);return;}
    if(goal && !prisoners.empty()){w.stopped=true;return;}
    if(goal){phase=Phase::Complete;emit(Cue::Victory);return;}
    bool airborne=w.jump;
    w.launch=b.kind=="U0027"?Motion::Launch:Motion::Jump;
    if(airborne){
        w.landing=7;
        a.playback={Motion::Land,0};
    }
    // A remote signal may already have powered the panel during approach.
    // No specialist action or press animation is required to walk past it.
    if(world.actors[w.target].active && terminal(b.kind) && world.actors[w.id].solver && world.solved){
        for(unsigned i=0;i<world.count;++i){
            if(world.actors[i].goal && world.actors[i].active){
                w.node=w.target;w.jump=false;aim(w,i);return;
            }
        }
    }
    w.node=w.target;
    if(!world.actors[w.node].active) operatorId[w.node]=w.id;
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
    if(b.kind=="U0022"){
        w.heading=direction(b);
        // The seated passenger flies over floor vectors on ejection.
        if(world.actors[w.id].parent==w.node){
            unsigned hit=world.count;
            float nearest=800;
            for(unsigned i=0;i<world.count;++i){
                auto& pad=layout[i];
                if(!pad.visible || !contact(pad.kind) || arrow(pad.kind) || std::abs(pad.z-b.z)>1) continue;
                float d=along(b,pad,w.heading,18);
                if(d>0 && d<nearest){hit=i;nearest=d;}
            }
            if(hit<world.count){aim(w,hit);return;}
        }
    }
    if(((b.kind=="U0026" || b.kind=="U0184") && !world.actors[w.node].active) || b.kind=="U0038") w.heading=direction(b);
    // Preserve the incoming lane when landing on the side of a wide seesaw.
    if((b.kind=="U0206" || b.kind=="U0027") && edges[w.node][w.heading]==world.count &&
       direction(b)%2!=w.heading%2 && w.z>b.z+76){
        Instance lane=b;
        if(w.heading%2) lane.y=w.y; else lane.x=w.x;
        unsigned next=world.count;
        float nearest=1e8f;
        for(unsigned j=0;j<world.count;++j){
            auto& o=layout[j];
            if(!o.visible || !contact(o.kind) || std::abs(o.z-b.z)>180) continue;
            float range=along(lane,o,w.heading,18);
            if(range>1 && range<nearest){nearest=range;next=j;}
        }
        if(next!=world.count){emit(Cue::Jump);aim(w,next);return;}
    }
    if(b.kind=="U0057"){
        roll(w.node,false);
        // A moving charge clears the lane for the agent behind it.
        bool rolling=std::any_of(bombs.begin(),bombs.end(),[&](auto& r){return r.id==w.node;});
        if(rolling){
            // Hold the launch button long enough for the rider to clear
            // the pusher's collision radius before following in the lane.
            w.wait=15;
            return;
        }
        for(auto& other:walkers) if(other.carrier==w.node && w.heading==direction(b)){
            w.heading^=2;
            break;
        }
        for(auto& other:walkers) if(other.id!=w.id && other.stopped &&
            std::hypot(objects[other.id].x-a.x,objects[other.id].y-a.y)<90){
            other.stopped=false;other.heading=direction(b);
            aim(other,edges[w.node][other.heading]);
        }
    }
    // Pause on a rope driver while the pulse travels through the pulleys.
    if(b.kind=="U0027" && world.actors[w.id].solver){
        for(unsigned i=0;i<world.linkCount;++i){
            auto& link=world.links[i];
            if(link.rope && link.path[0]==w.node){w.wait=15;return;}
        }
    }
    // A jumper can catch the higher spring across a recessed belt.
    if(arrow(b.kind) && world.actors[w.node].active && airborne){
        int out=direction(b);
        auto low=edges[w.node][out];
        if(low<world.count && layout[low].kind=="U0184" && layout[low].z<b.z && w.z>=b.z){
            float nearest=480;
            unsigned landing=world.count;
            for(unsigned j=0;j<world.count;++j){
                auto& pad=layout[j];
                if(!pad.visible || pad.kind!="U0177" || pad.z<=b.z || pad.z-b.z>432) continue;
                float distance=along(b,pad,out,18);
                if(distance>along(b,layout[low],out,18) && distance<nearest){nearest=distance;landing=j;}
            }
            if(landing<world.count){w.heading=out;w.jump=true;aim(w,landing);return;}
        }
    }
    if(arrow(b.kind)){
        unsigned ahead=edges[w.node][w.heading];
        bool firstVisit=std::none_of(w.turns.begin(),w.turns.end(),[&](const auto& t){return t.first==w.node;});
        if(!world.actors[w.node].active || (firstVisit &&
           (ahead==world.count || supportedWalk(a,layout[ahead])<1))){
            w.turns.emplace_back(w.node,w.heading);
            w.heading=direction(b);emit(Cue::Tile);
        }else if(edges[w.node][w.heading]==world.count){
            // A return from a dead-end switch resumes the approach lane.
            for(auto [id,approach]:w.turns) if(id==w.node)
                w.heading=edges[w.node][approach]!=world.count?approach:direction(b);
        }
    }
    else if(w.jump){
        if((b.kind=="U0206" || b.kind=="U0027") && edges[w.node][w.heading]==world.count){
            int axis=direction(b)^(world.actors[w.node].negative?2:0);
            if(edges[w.node][axis]!=world.count) w.heading=axis;
        }
        emit(Cue::Jump);
    }
    else if(b.kind=="U0181"){w.heading=direction(b)^(world.actors[w.node].negative?2:0);emit(Cue::Belt);}
    else if(world.actors[w.node].target || emitter(b.kind) || b.kind=="U0045" || b.kind=="U0175"){
        emit(Cue::Button);w.wait=15;return;
    }
    if(edges[w.node][w.heading]==world.count && world.actors[w.id].solver && (launcher(b.kind) || b.kind=="U0022" || world.solved)){
        w.waiting=true;return;
    }
    aim(w,edges[w.node][w.heading]);
}
void Mission::explode(unsigned index){
    emit(Cue::Explode);
    const auto& center=objects[index];
    auto ignite=[&](unsigned id,bool primary){
        const auto& o=objects[id];
        auto model=scene?scene->model(o.kind):nullptr;
        unsigned duration=model && model->explosionTicks>=12?model->explosionTicks:48;
        bursts.push_back({o.x,o.y,o.z+(primary?42.f:30.f),world.ticks,duration,id,primary});
    };
    ignite(index,true);
    for(unsigned i=0;i<world.count;++i){
        auto& b=objects[i];
        if(!breakable(b.kind) || std::abs(b.z-center.z)>100 || std::hypot(b.x-center.x,b.y-center.y)>155) continue;
        if(i!=index && b.visible) ignite(i,false);
        b.visible=false;
        world.actors[i].pending=true;
    }
    if(center.kind=="U0197A") objects[index].visible=false;
    // A beam continues past debris after a projectile clears the line.
    for(unsigned i=0;i<world.count;++i)
        if(world.actors[i].active && (layout[i].kind=="U0198" || layout[i].kind=="U0204")) laser(i);
}
// The rider and the rolling charge are separate bodies. Only a pusher
// can send a charge over a gap; a rolling charge must stay on the track.
void Mission::roll(unsigned id,bool launched){
    auto& src=objects[id];
    int heading=direction(src);
    unsigned hit=world.count;
    float nearest=1e9f;
    for(unsigned i=0;i<world.count;++i){
        auto& obj=objects[i];
        if(i==id || !obj.visible || std::abs(obj.z-src.z)>18) continue;
        if(!breakable(obj.kind) && obj.kind!="OG0019B" && obj.kind!="U0026") continue;
        float dist=along(src,obj,heading,18);
        if(dist>1 && dist<nearest){hit=i;nearest=dist;}
    }
    if(hit==world.count || (!launched && supportedWalk(src,objects[hit])<1)) return;
    bombs.push_back({id,hit,0,unsigned(std::ceil(nearest/(launched?13:8))),src.x,src.y,src.z,launched});
}
bool Mission::remoteExit(unsigned door) const {
    const auto& goal=world.actors[door];
    if(!goal.goal || !goal.active || goal.received<goal.required || !goal.tag) return false;
    // Follow the actual signal chain from the lock to its indicator to
    // the portal. A remote release does not require a run across the void.
    auto matches=[](Bytes target,Bytes tag){
        return target && tag && hal::equal(target,std::string(reinterpret_cast<const char*>(tag.data),tag.size).c_str());
    };
    unsigned first=512;
    for(unsigned j=0;j<world.count;++j){
        auto& lamp=world.actors[j];
        if(layout[j].kind!="OG0004" || !lamp.active || !matches(lamp.target,goal.tag)) continue;
        for(unsigned k=0;k<world.count;++k){
            auto& lock=world.actors[k];
            if(!lock.active || !matches(lock.target,lamp.tag)) continue;
            if(remote[k]) return true;
            for(unsigned n=0;n<world.linkCount;++n){
                auto& link=world.links[n];
                if(link.size && link.progress==link.size && link.path[link.size-1]==k) return true;
            }
            // Separate agents holding different switches cannot both be
            // routed through the exit. The final lock is the objective.
            if(operatorId[k]!=512){
                if(first!=512 && first!=operatorId[k]) return true;
                first=operatorId[k];
            }
        }
    }
    return false;
}
void Mission::mechanisms(){
    for(size_t j=bombs.size();j>0;--j){
        auto charge=bombs[j-1];
        auto& src=objects[charge.id];
        auto& dst=objects[charge.hit];
        float t=float(++bombs[j-1].elapsed)/charge.duration;
        src.x=charge.x+t*(dst.x-charge.x);
        src.y=charge.y+t*(dst.y-charge.y);
        src.z=charge.z+t*(dst.z-charge.z)+(charge.launched?320*t*(1-t):0);
        if(t<1) continue;
        bombs.erase(bombs.begin()+j-1);
        world.actors[charge.hit].pending=true;
        if(dst.kind=="U0026" && !charge.launched){
            src.angle=dst.angle;src.az=dst.az;
            roll(charge.id,true);
        }else{
            remote[charge.hit]=true;
            explode(charge.id);src.visible=false;
        }
    }
    for(unsigned i=0;i<world.count;++i){
        auto& actor=world.actors[i];
        if(!actor.active || actor.stored) continue;
        auto& o=objects[i];
        float t=std::min(1.f,(actor.age+1)/24.f);
        float sign=actor.negative?-1.f:1.f;
        for(unsigned j=0;j<world.linkCount;++j){
            auto& link=world.links[j];
            if(link.progress==link.size && link.path[link.size-1]==i) sign*=link.speed;
        }
        if(o.kind=="U0188" || o.kind=="U0186"){
            float height=o.kind=="U0186"?72.f:144.f;
            o.z=layout[i].z+height*t*t*(3-2*t);
        }
        if(o.kind=="U0209" || o.kind=="U0206" || o.kind=="U0027"){
            o.ax=std::cos(layout[i].angle);o.ay=-std::sin(layout[i].angle);o.az=0;
            o.angle=sign*t*(o.kind=="U0209"?turn:.47f);
        }
        if(o.kind=="U0074" || o.kind=="U0078" || o.kind=="U0067" || o.kind=="U0071"){
            o.az=1;o.ax=o.ay=0;
            o.angle=direction(layout[i])*turn+sign*.06f*std::min(actor.age,60u);
        }
    }
}
void Mission::simulate(){
    // A cell occupant is scenery until its own receiver fires. Spawn before
    // reservations so the first released step participates in collisions.
    for(auto it=prisoners.begin();it!=prisoners.end();){
        unsigned id=*it,cell=world.actors[id].parent;
        if(!world.actors[cell].active){++it;continue;}
        objects[id].z=layout[cell].z;
        auto& w=walkers.emplace_back(id,direction(layout[id]));
        aim(w,edges[id][w.heading]);
        it=prisoners.erase(it);
    }
    // Reserve destinations from a common tick snapshot before any contact fires.
    struct Move {float x,y,z;bool wait=false;};
    std::vector<Move> moves;
    for(auto& w:walkers){
        auto& a=objects[w.id];
        Move p{a.x,a.y,a.z};
        if(!w.stopped && w.carrier>=world.count && !w.wait && !w.waiting && !(world.actors[w.target].goal && world.actors[w.target].age<29)){
            float t=float(w.travel+1)/w.duration;
            if(t>w.supported) t=float(w.travel)/w.duration;
            auto next=path(w,t);
            p={next[0],next[1],next[2]};
        }
        moves.push_back(p);
    }
    for(size_t i=0;i<moves.size();++i) for(size_t j=i+1;j<moves.size();++j){
        auto& p=moves[i];auto& q=moves[j];
        // Reaching a launch pad is what frees its rider, not a collision.
        if(walkers[i].carrier==walkers[j].target || walkers[j].carrier==walkers[i].target) continue;
        if(std::abs(p.z-q.z)>39 || std::hypot(p.x-q.x,p.y-q.y)>=26) continue;
        auto& a=objects[walkers[i].id];auto& b=objects[walkers[j].id];
        if(std::hypot(p.x-q.x,p.y-q.y)>std::hypot(a.x-b.x,a.y-b.y)) continue;
        if(std::hypot(p.x-b.x,p.y-b.y)>=26) q.wait=true;
        else if(std::hypot(q.x-a.x,q.y-a.y)>=26) p.wait=true;
        else p.wait=q.wait=true;
    }
    bool moving=!bombs.empty();
    for(size_t j=0;j<walkers.size();++j){
        auto& w=walkers[j];
        if(w.stopped) continue;
        const auto& p=moves[j];
        if(p.wait && !w.wait && !w.waiting){
            // A teammate can remain at a used switch. If the exit is already
            // open on the return lane, reverse without passing through them.
            if(world.actors[w.id].solver && world.actors[w.target].active && world.solved){
                auto& here=objects[w.id];
                for(unsigned exit=0;exit<world.count;++exit){
                    if(!world.actors[exit].goal || !world.actors[exit].active) continue;
                    if(along(here,layout[exit],w.heading^2,18)<=0) continue;
                    w.heading^=2;
                    w.stalled=0;
                    aim(w,exit);
                    break;
                }
            }
            if(++w.stalled>90) w.stopped=true;
            moving|=!w.stopped;
            continue;
        }
        if(!w.waiting && w.carrier>=world.count) w.stalled=0;
        auto& a=objects[w.id];
        for(auto& beam:beams){
            float x=std::clamp(p.x,std::min(beam[0],beam[2]),std::max(beam[0],beam[2]));
            float y=std::clamp(p.y,std::min(beam[1],beam[3]),std::max(beam[1],beam[3]));
            if(std::abs(p.z-beam[4])<45 && std::hypot(p.x-x,p.y-y)<12){
                w.stopped=true;
                if(a.kind.rfind("T001",0)==0 || a.kind=="T0001") shocks.emplace_back(w.id,world.ticks);
                break;
            }
        }
        for(unsigned i=0;i<world.count && !w.stopped;++i){
            auto& o=objects[i];
            if(!o.visible || std::abs(o.z-p.z)>50 || std::hypot(o.x-p.x,o.y-p.y)>21) continue;
            if(breakable(o.kind)){
                // While riding, the charge owns the impact. Do not detonate
                // the same obstacle early with the rider's contact radius.
                if(w.carrier<world.count && layout[w.carrier].kind=="U0057") continue;
                if(a.kind=="T0013"){explode(i);continue;}
                if(++w.obstructed<120){moving=true;break;}
                collide(w);
            }
            if((o.kind=="OG0007" || world.actors[i].goal) && !world.actors[i].active) collide(w);
        }
        if(w.stopped) continue;
        if(w.obstructed){
            bool obstacle=false;
            for(auto& o:objects)
                if(o.visible && breakable(o.kind) && std::abs(o.z-p.z)<=50 && std::hypot(o.x-p.x,o.y-p.y)<=21) obstacle=true;
            if(obstacle) continue;
            w.obstructed=0;
        }
        if(w.carrier>=world.count && !world.actors[w.target].active && !specialist(a.kind,layout[w.target].kind) && w.travel+1>=w.duration){w.stopped=true;continue;}
        advance(w);
        moving|=!w.stopped;
    }
    for(auto& impact:impacts) moving|=impact.remaining!=0;
    for(unsigned i=0;i<world.count;++i) if(prisoners.empty() && world.actors[i].goal && remoteExit(i)){
        if(world.actors[i].age>=30 && phase==Phase::Running){phase=Phase::Complete;emit(Cue::Victory);}
        moving=true;
    }
    for(unsigned i=0;i<world.count;++i) moving|=world.actors[i].pending;
    for(unsigned j=0;j<world.linkCount;++j){
        auto& link=world.links[j];
        moving|=link.progress && link.progress<link.size;
    }
    // Losing a runner cannot be undone by a later signal from a teammate.
    if(!falls.empty() && !world.training){
        phase=Phase::Blocked;
        consume(Cue::Victory);
        emit(Cue::Fail);
        return;
    }
    if(!moving && world.training && phase==Phase::Running){
        reset();emit(Cue::Invalid);return;
    }
    if(!moving && phase==Phase::Running){phase=Phase::Blocked;emit(Cue::Fail);}
}
void Mission::tick(){
    for(auto& impact:impacts){
        if(impact.remaining && !--impact.remaining){
            if(breakable(layout[impact.target].kind)) explode(impact.target);
            else world.actors[impact.target].pending=true;
        }
    }
    world.tick();
    bursts.erase(std::remove_if(bursts.begin(),bursts.end(),[&](const Burst& b){
        return world.ticks-b.tick>=b.duration;
    }),bursts.end());
    for(unsigned i=0;i<world.count;++i){
        auto& a=world.actors[i];
        if(a.solver || a.mobile || objects[i].kind[0]=='T') objects[i].playback={};
        if(editable(i) && layout[i].kind!="OG0004"){
            auto& o=objects[i];
            float yaw=o.angle*o.az;
            o.angle=yaw+std::clamp(std::remainder(layout[i].angle*layout[i].az-yaw,4*turn),-.16f,.16f);
            o.ax=o.ay=0;o.az=1;
        }
        if(!a.active) continue;
        if(!a.age && layout[i].kind=="U0197A") explode(i);

        if(!a.age && std::getenv("ALPHA_TRACE")) std::printf("+%s(%.0f,%.0f)\n",layout[i].kind.c_str(),layout[i].x,layout[i].y);
        if(!a.age && emitter(layout[i].kind)) laser(i);
        auto& kind=layout[i].kind;
        if(!a.age && (kind=="U0206" || kind=="U0027" || kind=="U0038" || kind=="U0075" || kind=="U0017")) launch(i);
        if(a.goal){
            // OG9998 marks a scripted objective, not a walk-through door.
            if(phase==Phase::Running && prisoners.empty() && layout[i].kind=="OG9998"){
                phase=Phase::Complete;emit(Cue::Victory);return;
            }
            if(!a.age) emit(Cue::Door);
            auto model=scene?scene->model(kind):nullptr;
            if(model && model->openingTicks){
                objects[i].playback={Motion::Opening,a.age};
                continue;
            }
            float t=std::min(1.f,(a.age+1)/30.f);
            objects[i].z=layout[i].z+180*t*t*(3-2*t);
        }
    }
    if(phase!=Phase::Running) return;
    mechanisms();
    if(world.training){
        // These PUZ have no Goal actor. Count contacts, not elapsed time.
        const char* targets[]={"","U0205","U0188","U0204","U0027"};
        unsigned found=0,done=0;
        for(unsigned i=0;i<world.count;++i) if(layout[i].kind==targets[world.training]){
            ++found;
            if(world.actors[i].active && world.actors[i].age>=(world.training==1?0u:24u)) ++done;
        }
        if(found && done==found){phase=Phase::Complete;emit(Cue::Victory);return;}
    }
    simulate();
}
}
