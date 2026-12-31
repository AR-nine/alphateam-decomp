// Compare independent runs without opening a window or mutating a profile.
#include "engine/mission.hpp"
#include "hal/host.hpp"
#include "hal/save.hpp"
#include "engine/profile.hpp"
#include <algorithm>
#include <fstream>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <tuple>
using namespace engine;

struct Trial {
    std::unique_ptr<World> world=std::make_unique<World>();
    std::vector<Instance> objects;
    std::unique_ptr<Mission> mission;
    Trial(Bytes data,Scene& scene){
        if(!world->parse(data)) throw std::runtime_error("Bad PUZ");
        for(unsigned i=0;i<world->count;++i){
            auto& o=objects.emplace_back(world->actors[i]);
            if(o.kind=="CU0001" || o.kind=="CU0003") o.visible=false;
            if(o.visible) scene.load(o.kind);
        }
        mission=std::make_unique<Mission>(*world,objects,&scene);
    }
    // Try an edit sequence through the same rules as gameplay. Failure is
    // evidence against this sequence only, not proof of an impossible puzzle.
    std::string edit(const Trial& goal,bool rebuild){
        auto& m=*mission;
        auto tools=m.inventory();
        // Lift the payload first, then rebuild from the ground up.
        std::stable_sort(tools.begin(),tools.end(),[&](unsigned a,unsigned b){
            return objects[a].z>objects[b].z;
        });
        for(auto i:tools){
            auto& a=objects[i];
            auto& b=goal.objects[i];
            if(a.visible && (rebuild || !b.visible || a.x!=b.x || a.y!=b.y || a.z!=b.z) && !m.store(i)) return "store";
        }
        std::stable_sort(tools.begin(),tools.end(),[&](unsigned a,unsigned b){
            return goal.objects[a].z<goal.objects[b].z;
        });
        for(auto i:tools){
            auto& dest=goal.objects[i];
            if(!dest.visible) continue;
            // Orient a stored device before lowering it between neighbours.
            auto yaw=[](const Instance& o){return o.angle*o.az;};
            for(int k=0;k<4;++k){
                if(std::abs(std::remainder(yaw(objects[i])-yaw(dest),6.2831853f))<.01f) break;
                if(k==3) return "angle";
                m.select(i);
                m.reset();
            }
            if(!objects[i].visible && !m.place(i,dest.x,dest.y,dest.z)){
                std::string detail=dest.kind+":"+std::to_string(i)+":"+std::to_string(int(dest.x))
                    +":"+std::to_string(int(dest.y))+":"+std::to_string(int(dest.z));
                bool support=m.hasFloor(dest.x,dest.y,dest.z,i);
                for(auto id:tools){
                    auto& a=world->actors[id];
                    if(std::abs(a.z-dest.z)<1 && std::hypot(a.x-dest.x,a.y-dest.y)<1) support=true;
                }
                return (!support?"floor:":"occupied:")+detail;
            }
            if(m.negative(i)!=goal.mission->negative(i) && !m.reverse(i)) return "polarity";
        }
        if(!rebuild && world->linkCount==goal.world->linkCount){
            bool same=true;
            for(unsigned i=0;i<world->linkCount;++i){
                auto& a=world->links[i];
                auto& b=goal.world->links[i];
                if(a.size!=b.size || !std::equal(a.path,a.path+a.size,b.path)) same=false;
            }
            if(same) return "ok";
        }
        while(world->linkCount){
            unsigned before=world->linkCount;
            auto l=world->links[world->linkCount-1];
            if(!m.connect({l.path,l.path+l.size}) || world->linkCount>=before) return "unlink";
        }
        for(unsigned j=0;j<goal.world->linkCount;++j){
            auto& l=goal.world->links[j];
            if(!m.connect({l.path,l.path+l.size})) return "link";
        }
        return "ok";
    }
    using Sample=std::tuple<float,float,float,float,bool,bool,unsigned,Motion>;
    std::vector<Sample> trace;
    unsigned firstWin=0,firstOpen=0;
    unsigned captiveMoved=0,cellActivated=0,toolsRemoved=0;
    std::string captive="-";
    int run(){
        trace.clear();firstWin=firstOpen=captiveMoved=cellActivated=toolsRemoved=0;
        for(auto i:mission->inventory()) toolsRemoved+=world->actors[i].stored;
        unsigned prisoner=world->count;
        for(unsigned i=0;i<world->count;++i){
            auto p=world->actors[i].parent;
            if(p<world->count && objects[p].kind=="OG0048" && objects[i].kind.rfind("T001",0)==0){
                prisoner=i;
                captive=objects[i].kind;
                break;
            }
        }
        mission->run();
        auto initial=objects;
        for(unsigned t=1;t<=600;++t){
            mission->tick();
            if(prisoner<world->count){
                auto& a=objects[prisoner];
                auto& b=initial[prisoner];
                if(!captiveMoved && std::hypot(a.x-b.x,a.y-b.y)>1.f) captiveMoved=t;
                if(!cellActivated && world->actors[world->actors[prisoner].parent].active) cellActivated=t;
            }
            if(!firstOpen && mission->open()) firstOpen=t;
            if(!firstWin && mission->state()==Phase::Complete) firstWin=t;
            for(unsigned i=0;i<world->count;++i){
                auto& o=objects[i];
                auto& a=world->actors[i];
                trace.emplace_back(o.x,o.y,o.z,o.angle,o.visible,a.active,a.received,o.playback.motion);
            }
        }
        return int(mission->state());
    }
};
int main(int argc,char** argv){
    bool advance=argc==4 && std::string(argv[3])=="--advance";
    if(argc!=3 && !advance) return 2;
    auto disk=hal::mount(argv[1]);
    Resources assets{*disk};
    auto archive=disk->read("Etc.pac");
    std::vector<std::string> names;
    if(!hal::listMembers(archive,[](Bytes b,void* context){
        std::string name(reinterpret_cast<const char*>(b.data),b.size);
        if(name.size()==9 && name[0]=='M' && name[1]>='1' && name[1]<='4' && name.substr(5)==".PUZ")
            static_cast<std::vector<std::string>*>(context)->push_back(name);
    },&names) || names.size()!=51) return 3;
    std::sort(names.begin(),names.end());
    if(advance){
        // One process per mission. Never consult the player's profile.
        auto path=std::filesystem::u8path(argv[2])/"save.json";
        std::string bytes;
        engine::Profile profile;
        if(!hal::readProfile(path,bytes) || (!bytes.empty() && !profile.decode(bytes))) return 8;
        for(auto& name:names){
            if(profile.stars.count(name)) continue;
            Scene scene(assets,nullptr);
            auto data=hal::member(archive,name.c_str());
            auto plan=std::make_unique<World>();
            if(!plan->parse(hal::member(archive,(name.substr(0,5)+"_SOLVED.PUZ").c_str()))) return 4;
            Trial target(data,scene),player(data,scene);
            target.mission->apply(*plan);
            if(player.edit(target,true)!="ok" || player.run()!=int(Phase::Complete)) return 9;
            if(!profile.award(name) || profile.award(name) || !hal::writeProfile(path,profile.encode())) return 10;
            std::printf("saved %s %zu\n",name.c_str(),profile.stars.size());
            return 0;
        }
        return profile.stars.size()==names.size()?0:11;
    }
    if(std::adjacent_find(names.begin(),names.end())!=names.end()) return 7;
    std::ofstream out(argv[2]);
    out<<"id,stock,stock_win,imported,open,win,replay_equal,edit,edited,edited_win,turn_one,turn_wins,minimal,minimal_result,minimal_win,stock_links,import_links,empty,empty_win,removed,captive,stock_move,stock_cell_signal,import_move,import_cell_signal,empty_move,empty_cell_signal\n";
    bool valid=true;
    for(auto& name:names){
        Scene scene(assets,nullptr);
        auto data=hal::member(archive,name.c_str());
        auto plan=std::make_unique<World>();
        if(!plan->parse(hal::member(archive,(name.substr(0,5)+"_SOLVED.PUZ").c_str()))) return 4;
        Trial stock(data,scene), imported(data,scene), edited(data,scene);
        imported.mission->apply(*plan);
        Trial minimal(data,scene);
        auto action=edited.edit(imported,true);
        auto changes=minimal.edit(imported,false);
        auto playedMinimal=changes=="ok"?minimal.run():-1;
        Trial empty(data,scene);
        for(auto i:empty.mission->inventory())
            if(empty.objects[i].visible && !empty.mission->store(i)) return 6;
        int noTools=empty.run();
        int normal=stock.run(), applied=imported.run();
        auto trace=std::move(imported.trace);
        imported.mission->reset();
        auto win=imported.firstWin;
        bool same=imported.run()==applied && trace==imported.trace && imported.firstWin==win;
        int played=action=="ok"?edited.run():-1;
        unsigned turns=0,wins=0;
        for(auto i:imported.mission->inventory()){
            if(imported.objects[i].kind!="U0179") continue;
            Trial variant(data,scene);
            variant.mission->apply(*plan);
            variant.mission->select(i);
            ++turns;
            wins+=variant.run()==int(Phase::Complete);
        }
        auto premature=[](const Trial& t){
            return t.captiveMoved && (!t.cellActivated || t.captiveMoved<t.cellActivated);
        };
        if(!same || action!="ok" || changes!="ok" || playedMinimal!=applied || played!=applied ||
           minimal.firstWin!=win || edited.firstWin!=win ||
           noTools==int(Phase::Complete) || premature(stock) || premature(imported) ||
           premature(empty) || premature(edited) || premature(minimal) ||
           (imported.captive!="-" && (!imported.cellActivated || !imported.captiveMoved))){
            std::fprintf(stderr,"Layout or release mismatch in %s\n",name.c_str());
            valid=false;
        }
        out<<name.substr(0,5)<<','<<normal<<','<<stock.firstWin<<','<<applied<<','<<imported.firstOpen
           <<','<<win<<','<<same<<','<<action<<','<<played<<','<<edited.firstWin<<','<<turns<<','<<wins<<','<<changes<<','<<playedMinimal<<','<<minimal.firstWin
           <<','<<stock.world->linkCount<<','<<imported.world->linkCount<<','<<noTools<<','<<empty.firstWin
           <<','<<empty.toolsRemoved<<','<<stock.captive<<','<<stock.captiveMoved<<','<<stock.cellActivated
           <<','<<imported.captiveMoved<<','<<imported.cellActivated<<','<<empty.captiveMoved<<','<<empty.cellActivated
           <<std::endl;
    }
    return out && valid?0:5;
}
