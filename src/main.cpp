#include "engine/mission.hpp"
#include "hal/host.hpp"
#include <chrono>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <thread>

int main(int argc,char** argv) try {
    const bool smoke=argc>1 && std::strcmp(argv[1],"--smoke")==0;
    bool headless=argc>1 && std::strcmp(argv[1],"--headless")==0;
    bool audit=argc>1 && std::strcmp(argv[1],"--audit")==0;
    bool tour=argc>1 && std::strcmp(argv[1],"--tour")==0;
    headless|=audit;
    int first=(headless || smoke || audit || tour)?2:1;
    auto upper=[](std::string text){
        for(auto& c:text) if(c>='a' && c<='z') c-=32;
        return text;
    };
    auto isPuzzle=[](const std::string& s){return s.size()>4 && s.substr(s.size()-4)==".PUZ";};
    bool explicitRoot=argc>first && !isPuzzle(upper(argv[first]));
    std::setvbuf(stdout,nullptr,_IONBF,0);
    namespace fs=std::filesystem;
    fs::path root="extracted_game";
    if(!explicitRoot && !fs::is_directory(root)){
        auto base=fs::absolute(argv[0]).parent_path();
        for(int n=0;n<4;++n,base=base.parent_path()){
            root=base/"extracted_game";
            if(fs::is_directory(root)) break;
        }
    }
    if(explicitRoot) root=fs::u8path(argv[first++]);
    auto disk=hal::mount(root.u8string().c_str());
    engine::Resources resources{*disk};
    std::vector<std::string> names;
    if(!hal::listMembers(disk->read("Etc.pac"),[](hal::Bytes name,void* ctx){
        static_cast<std::vector<std::string>*>(ctx)->emplace_back(reinterpret_cast<const char*>(name.data),name.size);
    },&names)) throw std::runtime_error("Invalid Etc.pac");
    std::vector<std::string> levels;
    for(auto& name:names) if(isPuzzle(upper(name))) levels.push_back(upper(name));
    std::sort(levels.begin(),levels.end(),[](auto& a,auto& b){
        bool x=a.find("_SOLVED")!=a.npos,y=b.find("_SOLVED")!=b.npos;
        return x==y?a<b:x<y;
    });
    if(levels.empty()) throw std::runtime_error("No PUZ files");
    auto requested=argc>first?upper(argv[first]):audit?levels.front():"M1010.PUZ";
    auto it=std::find(levels.begin(),levels.end(),requested);
    if(it==levels.end()) throw std::runtime_error("Unknown puzzle "+requested);
    int current=int(it-levels.begin()),total=int(levels.size());
    int visited=0,failures=0;
    std::unique_ptr<hal::Host> host;
#ifdef DESKTOP
    if(!headless) host=hal::desktop(requested.c_str());
#else
    if(smoke || tour) throw std::runtime_error("Rebuild with DESKTOP=ON");
    headless=true;
#endif
    for(;;){
        if(host) host->clearScene();
        auto levelName=levels[current].c_str();
        engine::World world{};
        if(!world.parse(resources.get("Etc.pac",levelName))){
            std::fprintf(stderr,"Invalid PUZ %s\n",levelName);
            if(!audit) return 1;
            ++failures;
            if(++visited==total) return 1;
            current=(current+1)%total;
            continue;
        }
        std::printf("level=%s actors=%u\n",levelName,unsigned(world.count));
        unsigned missing=0;
        engine::Scene scene(resources,host.get());
        std::vector<engine::Instance> objects;
        for(unsigned i=0;i<world.count;++i){
            auto& obj=objects.emplace_back(world.actors[i]);
            if(obj.kind=="CU0001" || obj.kind=="CU0003") obj.visible=false;
            if(obj.visible) try {scene.load(obj.kind);}
            catch(const std::exception& error){
                obj.visible=false;
                ++missing;
                std::printf("skip %s %s %s\n",levelName,obj.kind.c_str(),error.what());
            }
        }
        std::printf("textures=%zu\n",scene.textureCount());
        std::printf("loaded %s skipped=%u\n",levelName,missing);
        auto mission=std::make_unique<engine::Mission>(world,objects);
        const bool automatic=headless || smoke;
        if(automatic){
            std::string solved=levelName;
            auto dot=solved.rfind('.');
            engine::World plan{};
            if(solved.find("_SOLVED")==solved.npos && plan.parse(resources.get("Etc.pac",solved.insert(dot,"_SOLVED").c_str())))
                mission->apply(plan);
            mission->run();
        }
        if(audit){
            for(int i=0;i<600;++i) mission->tick();
            std::printf("trial %s complete=%d\n",levelName,int(mission->state()==engine::Phase::Complete));
            failures+=missing!=0;
            current=(current+1)%total;
            if(++visited==total){
                std::printf("audited=%d incomplete=%d\n",visited,failures);
                return failures?2:0;
            }
            continue;
        }
        int page=0;
        std::array<hal::Bytes,unsigned(engine::Cue::Count)> samples{};
        {
            for(unsigned i=0;i<samples.size();++i){
                auto name=engine::soundName(engine::Cue(i));
                samples[i]=resources.get("Audio.pac",name);
                if(!samples[i]) throw std::runtime_error(name);
            }
        }
        using Clock=std::chrono::steady_clock;
        auto start=Clock::now();
        float cx=0,cy=-.19f,zoom=1.09f;
        auto projection=engine::camera(0,0,1);
        float left=1e9f,right=-1e9f,low=1e9f,high=-1e9f;
        for(auto& o:objects){
            if(!o.visible || o.kind[0]=='E' || o.kind[0]=='B') continue;
            float x=projection[0]*o.x+projection[4]*o.y;
            float y=projection[1]*o.x+projection[5]*o.y+projection[9]*o.z;
            left=std::min(left,x);right=std::max(right,x);
            low=std::min(low,y);high=std::max(high,y);
        }
        if(right>left || high>low){
            zoom=std::min(zoom,1.58f/std::max(right-left,high-low));
            cx=-zoom*(left+right)/2;
            cy=-zoom*(low+high)/2-.06f;
        }
        std::string lastTitle;
        while(!automatic || world.ticks<300){
            if(host){
                auto input=host->poll();
                if(input.quit) return automatic || tour?2:0;
                if(input.page && !automatic){page=input.page;break;}
                {
                    if(input.reset) mission->reset();
                    if(input.click){
                        auto view=engine::camera(cx,cy,zoom);
                        float best=1e6f;
                        unsigned pick=world.count;
                        for(unsigned i=0;i<world.count;++i){
                            if(!mission->editable(i)) continue;
                            const auto& o=objects[i];
                            float z=o.z+(i==mission->panelIndex()?20:4);
                            float dx=(view[0]*o.x+view[4]*o.y+view[8]*z+cx-input.x)*1.6f;
                            float dy=view[1]*o.x+view[5]*o.y+view[9]*z+cy-input.y;
                            float radius=.069f*zoom;
                            if(dx*dx+dy*dy<best && dx*dx+dy*dy<radius*radius){
                                best=dx*dx+dy*dy;
                                pick=i;
                            }
                        }
                        if(pick<world.count) mission->select(pick);
                    }
                    if(input.activate){
                        if(mission->state()==engine::Phase::Planning) mission->run();
                        else mission->reset();
                    }
                }
                float nextZoom=std::clamp(zoom+.16f*input.zoom,.1f,4.0f);
                cx*=nextZoom/zoom;
                cy*=nextZoom/zoom;
                zoom=nextZoom;
                cx+=input.dx*.02f;
                cy+=input.dy*.02f;
            }
            {
                mission->tick();
                for(unsigned i=0;i<samples.size();++i){
                    auto cue=engine::Cue(i);
                    if(!mission->consume(cue)) continue;
                    bool played=host && host->play(samples[i]);
                    std::printf("tick=%u cue=%s audio=%s\n",unsigned(world.ticks),engine::soundName(cue),
                                headless?"headless":played?"ok":"unavailable");
                }
            }
            if(host){
                {
                    std::string status=std::string("Alpha | ")+levelName+" | "+std::to_string(current+1)+"/"+std::to_string(total)+" PgUp/PgDn | ";
                    switch(mission->state()){
                        case engine::Phase::Planning:status+="Plan: click arrows to rotate | Space: run";break;
                        case engine::Phase::Running:status+="Running | R: stop";break;
                        case engine::Phase::Blocked:status+="Wrong direction | R: plan again";break;
                        case engine::Phase::Complete:status+="Complete | R: replay";break;
                    }
                    if(status!=lastTitle){host->title(status.c_str());lastTitle=status;}
                }
                host->begin(engine::camera(cx,cy,zoom));
                for(unsigned i=0;i<world.count;++i){
                    const auto& obj=objects[i];
                    if(obj.visible) scene.draw(obj.kind,obj.matrix(),world.actors[i].active?.7f:0,obj.playback);
                }
                if(smoke && world.ticks==1) host->capture("frame.bmp");
                if(smoke && world.ticks==54) host->capture("run.bmp");
                if(smoke && world.ticks==270) host->capture("finish.bmp");
                host->present();
                if(tour && world.ticks==5){
                    if(missing) return 2;
                    if(++visited>=5) return 0;
                    page=1;break;
                }
            }
            std::this_thread::sleep_until(start+std::chrono::nanoseconds(world.ticks*1000000000LL/60));
        }
        if(page){current=(current+page+total)%total;continue;}
        bool complete=mission->state()==engine::Phase::Complete;
        std::printf("ticks=%u door=%d complete=%d elapsed=%.3f\n",unsigned(world.ticks),
                    int(mission->open()),int(complete),std::chrono::duration<double>(Clock::now()-start).count());
        return automatic && world.ticks!=300 ? 2:0;
    }
} catch(const std::exception& e){
    std::fprintf(stderr,"%s\n",e.what());
    return 1;
}
