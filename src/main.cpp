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
    int first=(headless || smoke)?2:1;
    std::setvbuf(stdout,nullptr,_IONBF,0);
    namespace fs=std::filesystem;
    fs::path root="extracted_game";
    if(argc<=first && !fs::is_directory(root)){
        auto base=fs::absolute(argv[0]).parent_path();
        for(int n=0;n<4;++n,base=base.parent_path()){
            root=base/"extracted_game";
            if(fs::is_directory(root)) break;
        }
    }
    auto disk=hal::mount(argc>first?argv[first]:root.u8string().c_str());
    const char* levelName=argc>first+1?argv[first+1]:"M1010.PUZ";
    engine::Resources resources{*disk};
    engine::World world{};
    if(!world.parse(resources.get("Etc.pac",levelName))) throw std::runtime_error("Invalid puzzle");
    std::printf("level=%s actors=%u\n",levelName,unsigned(world.count));
    std::unique_ptr<hal::Host> host;
#ifdef DESKTOP
    if(!headless) host=hal::desktop(levelName);
#else
    if(smoke) throw std::runtime_error("Rebuild with DESKTOP=ON");
    headless=true;
#endif
    engine::Scene scene(resources,host.get());
    std::vector<engine::Instance> objects;
    for(unsigned i=0;i<world.count;++i){
        auto& obj=objects.emplace_back(world.actors[i]);
        if(obj.visible) scene.load(obj.kind);
    }
    std::printf("textures=%zu\n",scene.textureCount());
    std::unique_ptr<engine::Mission> mission;
    std::array<hal::Bytes,unsigned(engine::Cue::Count)> samples{};
    {
        mission=std::make_unique<engine::Mission>(world,objects);
        for(unsigned i=0;i<samples.size();++i){
            auto name=engine::soundName(engine::Cue(i));
            samples[i]=resources.get("Audio.pac",name);
            if(!samples[i]) throw std::runtime_error(name);
        }
    }
    const bool automatic=headless || smoke;
    using Clock=std::chrono::steady_clock;
    auto start=Clock::now();
    float cx=0,cy=-.19f,zoom=1.09f;
    std::string lastTitle;
    while(!automatic || world.ticks<300){
        if(host){
            auto input=host->poll();
            if(input.quit) break;
            if(mission){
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
            float nextZoom=std::clamp(zoom+.16f*input.zoom,.75f,4.0f);
            cx*=nextZoom/zoom;
            cy*=nextZoom/zoom;
            zoom=nextZoom;
            cx+=input.dx*.02f;
            cy+=input.dy*.02f;
        }
        if(mission){
            if(automatic){
                if(world.ticks==0) mission->select(mission->panelIndex());
                if(world.ticks==3){
                    auto solved=std::string(levelName);
                    auto dot=solved.rfind('.');
                    engine::World plan{};
                    if(dot!=std::string::npos && plan.parse(resources.get("Etc.pac",solved.insert(dot,"_SOLVED").c_str()))){
                        mission->apply(plan);
                    }
                }
                if(world.ticks==12) mission->run();
            }
            mission->tick();
            for(unsigned i=0;i<samples.size();++i){
                auto cue=engine::Cue(i);
                if(!mission->consume(cue)) continue;
                bool played=host && host->play(samples[i]);
                std::printf("tick=%u cue=%s audio=%s\n",unsigned(world.ticks),engine::soundName(cue),
                            headless?"headless":played?"ok":"unavailable");
            }
        } else world.tick();
        if(host){
            if(mission){
                std::string status=std::string("Alpha | ")+levelName+" | ";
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
            if(smoke && world.ticks==270) host->capture("finish.bmp");
            host->present();
        }
        std::this_thread::sleep_until(start+std::chrono::nanoseconds(world.ticks*1000000000LL/60));
    }
    bool complete=mission && mission->state()==engine::Phase::Complete;
    std::printf("ticks=%u door=%d complete=%d elapsed=%.3f\n",unsigned(world.ticks),
                int(mission && mission->open()),int(complete),std::chrono::duration<double>(Clock::now()-start).count());
    return automatic && (world.ticks!=300 || false) ? 2:0;
} catch(const std::exception& e){
    std::fprintf(stderr,"%s\n",e.what());
    return 1;
}
