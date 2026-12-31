// Conservative contact audit. A contact can also be a scripted interaction.
#include "engine/mission.hpp"
#include "engine/director.hpp"
#include "hal/host.hpp"
#include <fstream>
#include <set>
#include <tuple>
using namespace engine;
namespace {
struct Bounds {
    Vec lo{1e9f,1e9f,1e9f},hi{-1e9f,-1e9f,-1e9f};
    void add(Vec p){
        lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
        hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
    }
    bool inside(Vec p) const {
        return p.x>lo.x-9 && p.x<hi.x+9 && p.y>lo.y-9 && p.y<hi.y+9 && p.z>lo.z-21 && p.z<hi.z+21;
    }
};
// Full box/triangle separating-axis test after the cheap bounds check.
// The box covers the torso and head, leaving feet free to contact treads.
struct Triangle {
    Bounds bounds;
    Vec v[3];
    bool touches(Vec center) const {
        if(!bounds.inside(center)) return false;
        auto a=v[0]-center,b=v[1]-center,c=v[2]-center;
        auto separates=[&](Vec axis){
            float r=9*(std::abs(axis.x)+std::abs(axis.y))+21*std::abs(axis.z);
            float x=a.dot(axis),y=b.dot(axis),z=c.dot(axis);
            return std::min({x,y,z})>r || std::max({x,y,z})<-r;
        };
        if(separates((b-a).cross(c-a))) return false;
        for(auto edge:{b-a,c-b,a-c})
            if(separates({0,edge.z,-edge.y}) || separates({-edge.z,0,edge.x}) ||
               separates({edge.y,-edge.x,0})) return false;
        return true;
    }
};
struct Geometry {
    Matrix last{};
    Bounds all;
    std::vector<Triangle> triangles;
    void update(const Model& model,Matrix m){
        if(last==m) return;
        all={};last=m;triangles.clear();
        for(auto& entry:model.batches){
            const auto& vertices=entry.second.vertices;
            for(size_t i=0;i+2<vertices.size();i+=3){
                Triangle b;
                for(size_t j=i;j<i+3;++j){
                    auto& v=vertices[j];
                    auto pos=[&](int k){return m[k]*v.x+m[k+4]*v.y+m[k+8]*v.z+m[12+k];};
                    Vec p{pos(0),pos(1),pos(2)};
                    b.v[j-i]=p;b.bounds.add(p);all.add(p);
                }
                triangles.push_back(b);
            }
        }
    }
    bool touches(Vec p) const {
        return all.inside(p) && std::any_of(triangles.begin(),triangles.end(),[&](const Triangle& b){return b.touches(p);});
    }
};
}
int main(int argc,char** argv){
    if(argc!=3) return 2;
    auto disk=hal::mount(argv[1]);
    auto archive=disk->read("Etc.pac");
    std::ofstream out(argv[2]);
    if(!out) return 2;
    out<<"level,layout,agent,object,index,first,last,ticks,end,distance,parent,side_control\n";
    std::vector<std::string> levels;
    hal::listMembers(archive,[](Bytes b,void* ctx){
        std::string n(reinterpret_cast<const char*>(b.data),b.size);
        if(n.size()==9 && n[0]=='M' && n[1]>='0' && n[1]<='4' && n.substr(5)==".PUZ")
            static_cast<std::vector<std::string>*>(ctx)->push_back(n);
    },&levels);
    std::set<std::string> kinds;
    unsigned wins=0,missing=0,embedded=0;
    for(auto& name:levels){
        Scene scene({*disk},nullptr);
        for(int solved=0;solved<2;++solved){
            auto w=std::make_unique<World>();
            if(!w->parse(hal::member(archive,name.c_str()))) return 3;
            std::vector<Instance> list;
            for(unsigned i=0;i<w->count;++i){
                auto& a=list.emplace_back(w->actors[i]);
                if(a.kind=="CU0001" || a.kind=="CU0003") a.visible=false;
                if(a.visible) scene.load(a.kind);
            }
            Mission m(*w,list,&scene);
            if(solved && !w->training){
                auto plan=std::make_unique<World>();
                if(!plan->parse(hal::member(archive,(name.substr(0,5)+"_SOLVED.PUZ").c_str()))) return 4;
                m.apply(*plan);
            }else if(w->training>1){
                if(!solved) continue;
                const char* routes[]={"","","U0045 U0188","U0175 U0204","U0078 U0074 U0027"};
                std::istringstream path(routes[w->training]);
                std::vector<unsigned> ids;
                for(std::string k;path>>k;) for(unsigned i=0;i<w->count;++i) if(list[i].kind==k) ids.push_back(i);
                if(!m.connect(ids)) return 5;
            }
            std::vector<Geometry> meshes(list.size());
            struct Hit {unsigned first=0,last=0,count=0;float distance=1e9f;};
            std::map<std::pair<unsigned,unsigned>,Hit> hits;
            Orbit orbit(*w,list,scene.platforms(list),&scene);
            Director director;
            m.run();
            unsigned t=0;
            for(;t<=600;++t){
                if(t) m.tick();
                if(m.state()==Phase::Complete) director.update(orbit,m,list,scene,true,{});
                for(unsigned j=0;j<w->count;++j){
                    const auto& b=list[j];
                    if(!b.visible || b.kind.rfind("T001",0)==0) continue;
                    const auto* model=scene.model(b.kind);
                    if(!model){if(!t) ++missing;continue;}
                    kinds.insert(b.kind);
                    meshes[j].update(*model,b.matrix());
                    for(unsigned i=0;i<w->count;++i){
                        if(list[i].kind.rfind("T001",0)!=0) continue;
                        auto a=m.displayed(i);
                        if(!a.visible) continue;
                        auto touches=[&](Vec feet){return meshes[j].touches(feet+Vec{0,0,32});};
                        bool pose=director.staged && director.agentId==i && touches(director.stage);
                        if(!pose && !touches({a.x,a.y,a.z})) continue;
                        if(m.state()==Phase::Complete && m.sideControl(j)) ++embedded;
                        auto& h=hits[{i,j}];
                        if(!h.count++) h.first=t;
                        h.last=t;
                        float distance=std::hypot(a.x-b.x,a.y-b.y);
                        if(pose) distance=std::min(distance,std::hypot(director.stage.x-b.x,director.stage.y-b.y));
                        h.distance=std::min(h.distance,distance);
                    }
                }
                if(m.state()!=Phase::Running) break;
            }
            wins+=solved && m.state()==Phase::Complete;
            for(auto& [pair,h]:hits){
                auto [i,j]=pair;
                out<<name<<','<<solved<<','<<list[i].kind<<','<<list[j].kind<<','<<j<<','<<h.first<<','<<h.last<<','<<h.count<<','<<(h.last==t)<<','<<h.distance<<','<<(w->actors[i].parent==j)<<','<<m.sideControl(j)<<'\n';
            }
        }
    }
    std::printf("levels=%zu models=%zu missing=%u wins=%u\n",levels.size(),kinds.size(),missing,wins);
    std::printf("Victory contacts with side controls: %u\n",embedded);
    return wins==55 && !missing && !embedded && out?0:1;
}
