#include "engine/hud.hpp"
#include "engine/effects.hpp"
#include "hal/video.hpp"
#include <chrono>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <thread>

int main(int argc,char** argv) try {
    const bool smoke=argc>1 && std::strcmp(argv[1],"--smoke")==0;
    bool preview=argc>1 && std::strcmp(argv[1],"--intro-test")==0;
    bool headless=argc>1 && std::strcmp(argv[1],"--headless")==0;
    bool audit=argc>1 && std::strcmp(argv[1],"--audit")==0;
    bool full=argc>1 && std::strcmp(argv[1],"--gl-audit")==0;
    bool tour=full || (argc>1 && std::strcmp(argv[1],"--tour")==0);
    headless|=audit;
    int first=(preview || headless || smoke || audit || tour)?2:1;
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
    bool muted=false,debug=false,enhanced=true;
    int visited=0,failures=0;
    // Keep this backing buffer alive longer than SDL_mixer's cached chunks.
    std::vector<uint8_t> footfall;
    std::unique_ptr<hal::Host> host;
#ifdef DESKTOP
    if(!headless) host=hal::desktop(requested.c_str());
#else
    if(smoke || tour) throw std::runtime_error("Rebuild with DESKTOP=ON");
    headless=true;
#endif
    if(host && (preview || (argc==first && !tour && !smoke))){
        auto path=fs::absolute(argv[0]).parent_path()/"intro.cache";
        if(!fs::exists(path)) path=path.parent_path().parent_path()/"intro.cache";
        if(auto movie=hal::video(path)){
            if(!hal::intro(*host,*movie,preview)) return 0;
            if(preview) return 0;
        }else if(preview) throw std::runtime_error("Missing or invalid intro.cache");
    }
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
        // Some saved layouts omit the solver tag even when several agents move.
        auto suffix=levels[current].find("_SOLVED.PUZ");
        if(suffix!=std::string::npos){
            auto base=std::make_unique<engine::World>();
            auto original=levels[current].substr(0,suffix)+".PUZ";
            bool assigned=false;
            for(unsigned i=0;i<world.count;++i) assigned|=world.actors[i].solver;
            if(!assigned && base->parse(resources.get("Etc.pac",original.c_str()))){
                for(unsigned i=0;i<base->count;++i) if(base->actors[i].solver){
                    auto id=base->actors[i].name;
                    std::string key(reinterpret_cast<const char*>(id.data),id.size);
                    for(unsigned j=0;j<world.count;++j)
                        if(id && hal::equal(world.actors[j].name,key.c_str())) world.actors[j].solver=true;
                }
            }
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
        if(audit){
            mission->run();
            for(int i=0;i<600;++i) mission->tick();
            std::printf("baseline %s state=%d\n",levelName,int(mission->state()));
            mission->reset();
            world.ticks=0;
        }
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
            std::printf("trial %s complete=%d state=%d\n",levelName,int(mission->state()==engine::Phase::Complete),int(mission->state()));
            failures+=missing!=0;
            current=(current+1)%total;
            if(++visited==total){
                std::printf("audited=%d incomplete=%d\n",visited,failures);
                return failures?2:0;
            }
            continue;
        }
        engine::Toolbox toolbox(*mission,objects,scene);
        std::unique_ptr<engine::Hud> hud;
        if(host) hud=std::make_unique<engine::Hud>(resources,*host);
        int page=0;
        std::array<hal::Bytes,unsigned(engine::Cue::Count)> samples{};
        std::array<std::string,unsigned(engine::Cue::Count)> sampleNames{};
        bool rejected=false;
        {
            for(unsigned i=0;i<samples.size();++i){
                auto cue=engine::Cue(i);
                auto& name=sampleNames[i];
                name=engine::soundName(cue);
                if(cue==engine::Cue::Victory){
                    for(unsigned j=0;j<world.count;++j) if(world.actors[j].solver){
                        auto candidate=objects[j].kind+"_VICTORY.DDS";
                        if(resources.get("Audio.pac",candidate.c_str())) name=candidate;
                        break;
                    }
                }
                if(cue==engine::Cue::Door && mission->doorIndex()<world.count &&
                   objects[mission->doorIndex()].kind=="OG0051") name="OG0051_OPENING.DDS";
                samples[i]=resources.get("Audio.pac",name.c_str());
                // No dedicated footstep in the running clip. Use a quiet 100 ms impact.
                if(cue==engine::Cue::Step && samples[i].size>=4428){
                    if(footfall.empty()){
                        auto src=samples[i].data;
                        footfall.assign(src,src+4428);
                        for(int frame=0;frame<2205;++frame){
                            int j=18+2*frame;
                            int value=int16_t(src[j]|src[j+1]<<8);
                            uint16_t faded=uint16_t(value*(2205-frame)/(2205*6));
                            footfall[j]=uint8_t(faded);footfall[j+1]=uint8_t(faded>>8);
                        }
                    }
                    samples[i]={footfall.data(),uint32_t(footfall.size())};
                }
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
            zoom=std::min(zoom,1.39f/std::max(right-left,high-low));
            cx=-zoom*(left+right)/2;
            cy=-zoom*(low+high)/2+.06f;
        }
        engine::Menu menu(levels);
        std::string lastTitle,lastMusic;
        engine::Effects fx(resources.get("Etc.pac",levelName));
        float followX=0,followY=0,focus=0;
        auto drawScene=[&](){
            float tx=0,ty=0,strength=0;
            if(mission->state()==engine::Phase::Running){
                for(unsigned i=0;i<world.count;++i) if(world.actors[i].solver && objects[i].visible){
                    auto& o=objects[i];
                    tx=-(projection[0]*o.x+projection[4]*o.y)*zoom;
                    ty=-(projection[1]*o.x+projection[5]*o.y+projection[9]*o.z)*zoom;
                    strength=.45f;
                    break;
                }
            }
            if(mission->state()==engine::Phase::Planning) followX=followY=focus=0;
            if(!menu.open){
                focus+=(strength-focus)*.045f;
                followX+=((tx-cx)*strength-followX)*.045f;
                followY+=((ty-cy)*strength-followY)*.045f;
            }
            float scale=1+focus*.45f;
            auto view=engine::camera((cx+followX)*scale,(cy+followY)*scale,zoom*scale);
            if(enhanced) fx.update(*mission,toolbox,objects,scene);
            host->environment(enhanced?fx.air:hal::Atmosphere{});
            host->begin(view);
            for(unsigned i=0;i<world.count;++i){
                const auto& obj=objects[i];
                bool selected=toolbox.selected>=0 && mission->inventory()[toolbox.selected]==i;
                if(obj.visible) scene.draw(obj.kind,obj.matrix(),selected?1.f:world.actors[i].active?.7f:0,obj.playback);
            }
            if(enhanced) host->effects(fx.triangles);
            if(debug) hud->wires(*mission,toolbox,objects,view);
            hud->draw(levelName,*mission,toolbox,objects);
        };
        auto soundtrack=[&](){
            int episode=levelName[0]=='M' && levelName[1]>='1' && levelName[1]<='4'?levelName[1]-'0':1;
            std::string bank=mission->state()==engine::Phase::Running?"GO":"BUILD";
            std::string track=muted?"off":bank+std::to_string(episode)+"LOOP.DDS";
            if(track==lastMusic) return;
            lastMusic=track;
            auto data=muted?hal::Bytes{}:resources.get("Audio.pac",track.c_str());
            bool ok=host->music(data);
            std::printf("music=%s status=%s\n",track.c_str(),ok && (muted || data)?"ok":"unavailable");
        };
        Clock::time_point pauseStart{};

        while(!automatic || world.ticks<300){
            if(host){
                auto input=host->poll();
                if(input.quit) return automatic || tour?2:0;
                if(input.debug) debug=!debug;
                if(input.mute) muted=!muted;
                if(!automatic && (input.menu || menu.open)){
                    if(!menu.open) pauseStart=Clock::now();
                    auto action=menu.input(input,current);
                    if(action==engine::Menu::Action::Quit) return 0;
                    if(action==engine::Menu::Action::Restart || action==engine::Menu::Action::Choose){
                        page=action==engine::Menu::Action::Restart?total:menu.choice()-current;
                        if(!page) page=total;
                        break;
                    }
                    if(menu.open){
                        soundtrack();
                        drawScene();
                        hud->menu(menu,muted);
                        host->present();
                        std::this_thread::sleep_for(std::chrono::milliseconds(16));
                        continue;
                    }
                    start+=Clock::now()-pauseStart;
                    input={};
                }
                if(input.page && !automatic){page=input.page;break;}
                {
                    if(input.reset) mission->reset();
                    if(!automatic){
                        toolbox.handle(input,engine::camera(cx,cy,zoom));
                        rejected=toolbox.invalid && (input.click || input.put);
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
                    if(!mission->consume(cue) && !(rejected && cue==engine::Cue::Invalid)) continue;
                    bool played=host && host->play(samples[i]);
                    std::printf("tick=%u cue=%s audio=%s\n",unsigned(world.ticks),sampleNames[i].c_str(),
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
                soundtrack();
                drawScene();
                if(tour && !visited && world.ticks==3){
                    menu.filter(0,current);
                    hud->menu(menu,muted);
                    host->capture("menu.bmp");
                }
                if(tour && !visited && world.ticks==2) host->capture("planning.bmp");
                if(smoke && world.ticks==1) host->capture("frame.bmp");
                if(smoke && world.ticks==54) host->capture("run.bmp");
                if(smoke && world.ticks==270) host->capture("finish.bmp");
                host->present();
                if(tour && world.ticks==5){
                    if(missing) return 2;
                    if(++visited>=(full?total:5)){std::printf("GL scenes=%d\n",visited);return 0;}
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
