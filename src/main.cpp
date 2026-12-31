#include "engine/director.hpp"
#include "engine/frame_clock.hpp"
#include "engine/gamepad.hpp"
#include "engine/hq.hpp"
#include "engine/hud.hpp"
#include "engine/sequence.hpp"
#include "engine/effects.hpp"
#include "hal/video.hpp"
#include "hal/save.hpp"
#include <chrono>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <thread>
#include "verification.hpp"

int main(int argc,char** argv) try {
    const bool reel=argc>1 && std::strcmp(argv[1],"--reel-test")==0;
    const bool blastTest=argc>1 && std::strcmp(argv[1],"--blast-test")==0;
    const bool impactTest=argc>1 && std::strcmp(argv[1],"--impact-test")==0;
    const bool fallTest=impactTest || (argc>1 && std::strcmp(argv[1],"--fall-test")==0);
    const bool shots=argc>1 && std::strcmp(argv[1],"--shots")==0;
    const bool smoke=blastTest || reel || fallTest || shots || (argc>1 && std::strcmp(argv[1],"--smoke")==0);
    bool showcase=argc>1 && std::strcmp(argv[1],"--showcase")==0;
    bool playback=argc>1 && std::strcmp(argv[1],"--intro-play")==0;
    bool preview=playback || (argc>1 && std::strcmp(argv[1],"--intro-test")==0);
    bool headless=argc>1 && std::strcmp(argv[1],"--headless")==0;
    bool audit=argc>1 && std::strcmp(argv[1],"--audit")==0;
    bool full=argc>1 && std::strcmp(argv[1],"--gl-audit")==0;
    bool padPreview=argc>1 && std::strcmp(argv[1],"--pad-preview")==0;
    bool checkWorld=padPreview || (argc>1 && std::strcmp(argv[1],"--check-world")==0);
    bool tour=checkWorld || full || (argc>1 && std::strcmp(argv[1],"--tour")==0);
    headless|=audit;
    int first=(showcase || preview || headless || smoke || audit || tour)?2:1;
    auto upper=[](std::string text){
        for(auto& c:text) if(c>='a' && c<='z') c-=32;
        return text;
    };
    auto isPuzzle=[](const std::string& s){return s.size()>4 && s.substr(s.size()-4)==".PUZ";};
    bool explicitRoot=argc>first && !isPuzzle(upper(argv[first]));
    std::setvbuf(stdout,nullptr,_IONBF,0);
    namespace fs=std::filesystem;
    Verification verify;
    verify.enabled=argc==1 && std::getenv("ALPHA_VERIFY") && std::strcmp(std::getenv("ALPHA_VERIFY"),"1")==0 && fs::current_path().filename()=="audit_1to1";
    if(verify.enabled && fs::exists("save.json")) throw std::runtime_error("Verification requires a fresh directory");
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
    engine::Subtitles subtitles(disk->read("OGEL_RU.SUB"));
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
    using engine::Screen;
    engine::Panel panel;

    bool home=!headless && !smoke && !tour && !preview && (argc==first || upper(argv[first])=="MM.PUZ");
    if(home) panel.show(Screen::Headquarters);
    auto requested=home?"MM.PUZ":argc>first?upper(argv[first]):audit?levels.front():"M1010.PUZ";
    auto it=std::find(levels.begin(),levels.end(),requested);
    if(it==levels.end()) throw std::runtime_error("Unknown puzzle "+requested);
    int current=int(it-levels.begin()),total=int(levels.size());
    engine::Profile profile;
    bool& muted=profile.mute;
    bool& enhanced=profile.effects;
    bool debug=false;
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
    fs::path savePath;
    if(host && !preview && !tour && !smoke && !showcase){
        savePath=verify.enabled?fs::absolute("save.json"):fs::u8path(host->profilePath());
        std::string bytes;
        bool ok=!savePath.empty() && hal::readProfile(savePath,bytes);
        if(ok && bytes.empty()){
            ok=hal::readProfile(savePath.parent_path()/"profile.dat",bytes);
            if(ok) ok=(bytes.empty() || profile.legacy(bytes)) && hal::writeProfile(savePath,profile.encode());
        }else if(ok) ok=profile.decode(bytes);
        if(!ok){
            std::fprintf(stderr,"Cannot load profile. Leaving existing file untouched.\n");
            savePath.clear();
        }
#ifdef DESKTOP
        if(int msaa=profile.options.v[hal::Msaa]){
            host.reset();
            try {host=hal::desktop(requested.c_str(),1<<msaa);}
            catch(const std::exception& e){
                std::fprintf(stderr,"MSAA unavailable: %s\\n",e.what());
                host=hal::desktop(requested.c_str());
                profile.options.v[hal::Msaa]=0;
            }
        }
#endif
        host->configure(profile.options,profile.volume);
    }
    const char* fpsProbe=shots?std::getenv("ALPHA_TEST_FPS"):nullptr;
    if(fpsProbe && host){
        auto& o=profile.options;
        auto rates=hal::Options::rates;
        int index=0;
        while(index<7 && std::to_string(rates[index])!=fpsProbe) ++index;
        if(index==7) throw std::runtime_error("Unsupported FPS test rate");
        o.v[hal::FrameLimit]=index;
        o.v[hal::ShowFps]=1;
        o.v[hal::Vsync]=0;
        host->configure(o,profile.volume);
    }
    auto persist=[&](){
        if(!savePath.empty() && !hal::writeProfile(savePath,profile.encode())) std::fprintf(stderr,"Cannot save profile\n");
    };
#ifdef DESKTOP
    if(host && (preview || (home && !showcase))){
        auto before=std::chrono::steady_clock::now();
        if(auto movie=hal::video(root/"lmiintro.avi")){
            std::printf("AVI index %.1f ms frames=%u\n",std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-before).count(),movie->count());
            if(!hal::intro(*host,*movie,preview && !playback,verify.enabled)) return preview?2:0;
            if(preview) return 0;
        }else if(preview) throw std::runtime_error("Missing IV50 decoder or invalid AVI");
    }
#endif
    unsigned demoIndex=0;
    for(;;){
        if(host) host->clearScene();
        verify.frames=verify.plans=0;verify.started=false;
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
        auto mission=std::make_unique<engine::Mission>(world,objects,&scene);
        const bool automatic=headless || smoke;
        if(audit){
            mission->run();
            for(int i=0;i<600;++i) mission->tick();
            std::printf("baseline %s state=%d\n",levelName,int(mission->state()));
            mission->reset();
            world.ticks=0;
        }
        if(fallTest) mission->run();
        if(automatic && !fallTest && !reel){
            std::string solved=levelName;
            auto dot=solved.rfind('.');
            engine::World plan{};
            if(shots && world.training) verify.prepare(*mission,resources,objects,world.training,levelName);
            else if(solved.find("_SOLVED")==solved.npos && plan.parse(resources.get("Etc.pac",solved.insert(dot,"_SOLVED").c_str())))
                mission->apply(plan);
            mission->run();
        }
        if(audit){
            for(int i=0;i<600;++i) mission->tick();
            std::printf("trial %s complete=%d state=%d\n",levelName,int(mission->state()==engine::Phase::Complete),int(mission->state()));
            if(mission->state()!=engine::Phase::Complete){
                std::printf("stop %s",levelName);
                for(unsigned j=0;j<world.count;++j){
                    auto& o=objects[j];
                    if(o.kind.find("T001")==0)
                        std::printf(" %s%s(%.0f,%.0f,%.0f)",o.kind.c_str(),world.actors[j].solver?"*":"",o.x,o.y,o.z);
                    if(world.actors[j].goal) std::printf(" door%u/%u",world.actors[j].received,world.actors[j].required);
                }
                std::printf("\n");
            }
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
        if(hud){hud->profile=&profile;hud->scene=&scene;}
        int page=0;
        std::array<hal::Bytes,unsigned(engine::Cue::Count)> samples{};
        std::array<std::string,unsigned(engine::Cue::Count)> sampleNames{};
        bool rejected=false;
        {
            for(unsigned i=0;i<samples.size();++i){
                auto cue=engine::Cue(i);
                auto& name=sampleNames[i];
                name=engine::soundName(cue);
                if(hud && (cue==engine::Cue::Rotate || cue==engine::Cue::Place)){
                    auto& sounds=hud->layout.sounds;
                    auto it=sounds.find(cue==engine::Cue::Rotate?"UnitRotateSound":"DragValidSound");
                    if(it!=sounds.end()) name=upper(it->second);
                }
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
        engine::Headquarters hq(resources.get("Etc.pac",levelName));
        engine::Gamepad gamepad;
        engine::Settings settings;
        engine::Remap remap;
        engine::Director director;
        engine::CameraDrag cameraDrag;
        engine::Orbit orbit(world,objects,toolbox.platforms(),&scene);
        engine::Menu menu(levels);
        if(full){
            const auto& bank=orbit.cameras;
            unsigned scripted=0,cuts=0;
            engine::Shot origin{orbit.eye(),orbit.forward(),orbit.fov,{},{}};
            for(const auto& goal:bank.shots){
                scripted+=!goal.tag.empty();
                bool clear=orbit.clearFlight(origin.eye,goal.eye);
                cuts+=!clear;
                for(int tick=0;tick<=18;++tick){
                    auto sample=engine::flight(origin,goal,clear?tick/18.f:float(tick>0));
                    auto matrix=engine::perspective(sample.eye,sample.forward,sample.fov,bank.nearZ,bank.farZ);
                    for(float v:matrix) if(!std::isfinite(v)) return 3;
                    if(std::abs(sample.forward.length()-1)>.001f) return 3;
                    if(tick==18 && ((sample.eye-goal.eye).length()>.01f ||
                       (sample.forward-goal.forward).length()>.002f)) return 3;
                }
            }
            std::printf("camera audit %s shots=%zu scripted=%u cuts=%u\n",levelName,bank.shots.size(),scripted,cuts);
        }
        if(hud) menu.layout=&hud->layout;
        std::string lastTitle,lastMusic;
        engine::Effects fx(resources.get("Etc.pac",levelName));
        if(host && scene.model("T0001")){
            auto light=resources.get("Map.pac","CRN02.TGA");
            if(light) fx.blue=host->texture(hal::decodeTga(light));
        }
        engine::Sequence sequence(resources,world.source,levelName);
        const bool demo=levels[current].rfind("DEMO",0)==0;
        const bool credits=levels[current]=="CREDITS.PUZ";
        bool cinematic=false,spoken=false,ending=false,dialog=false;
        unsigned reelTick=0;
        auto menuStart=Clock::now(),idleSince=menuStart;
        auto storyNext=Clock::time_point::max();
        auto goalUntil=Clock::time_point::min();
        bool pinned=false;
        auto objectiveVoice=resources.get("Locale_en.pac",(engine::Catalog::id(levelName)+"_EN.DDS").c_str());
        auto explain=[&](){
            goalUntil=Clock::now()+std::chrono::seconds(12);
            bool played=objectiveVoice && host->narration(objectiveVoice);
            if(verify.enabled) std::printf("objective %s bytes=%u audio=%d\n",levelName,unsigned(objectiveVoice.size),int(played));
        };
        unsigned showcaseTick=0;
        auto drawScene=[&](){
            if(verify.enabled){verify.bounds.clear();hud->textBounds=&verify.bounds;}
            auto status="LEGO Alpha Team - "+engine::Catalog::utf8(hud->catalog.mission(levelName,profile.russian));
            if(status!=lastTitle){host->title(status.c_str());lastTitle=status;}
            hud->debug=debug;
            hud->objective=pinned || (mission->state()==engine::Phase::Planning && Clock::now()<goalUntil);
            hud->smart=director.automatic;
            auto view=director.active?director.shot:orbit.view();
            fx.shadows=profile.options.v[hal::Shadows];
            fx.particles=profile.options.v[hal::Particles];
            if(enhanced) fx.update(*mission,toolbox,objects,scene);
            host->environment(enhanced?fx.air:hal::Atmosphere{});
            if(levels[current]=="MM.PUZ"){
                view=hq.view();
                scene.hover=panel.screen==Screen::Headquarters && !menu.open?panel.selected:-1;
            }
            scene.frame=cinematic?reelTick:world.ticks;
            view=host->display().projectView(view);
            host->begin(view);
            for(unsigned i=0;i<world.count;++i){
                const auto obj=mission->displayed(i);
                bool selected=toolbox.selected>=0 && mission->inventory()[toolbox.selected]==i;
                auto playback=obj.playback;
                if(obj.kind.rfind("B00",0)==0){
                    playback={obj.kind=="B0007"?engine::Motion::Walk:engine::Motion::Idle,scene.frame};
                    if(dialog && obj.kind=="B0001")
                        playback={ending?engine::Motion::Defeat:engine::Motion::Speak,reelTick};
                }
                if(credits && obj.kind[0]=='T') playback={engine::Motion::Fidget,reelTick+i*17};
                if(director.automatic && mission->state()==engine::Phase::Complete && director.agentId==i && director.elapsed>=director.closeStart){
                    auto m=scene.model(obj.kind);
                    if(m && m->victoryTicks) playback={engine::Motion::Victory,director.elapsed-director.closeStart};
                    else playback={engine::Motion::Fidget,director.elapsed};
                }
                if(levels[current]=="MM.PUZ" && obj.kind[0]=='T'){
                    // HQ has no simulation ticks. Stagger the idle gestures.
                    unsigned ticks=showcase?showcaseTick:unsigned(std::chrono::duration<double>(Clock::now()-menuStart).count()*60);
                    unsigned local=(ticks+(obj.kind=="T0001"?225u:0u))%480;
                    playback=local<330?engine::Playback{engine::Motion::Idle,local}:
                                       engine::Playback{engine::Motion::Fidget,local-330};
                }
                auto transform=obj.matrix();
                if(dialog && obj.kind=="B0001"){
                    for(auto& s:orbit.cameras.shots) if(s.tag=="OGEL_CAM"){
                        transform=engine::pose(obj.x,obj.y,obj.z,std::atan2(s.eye.x-obj.x,obj.y-s.eye.y));
                        break;
                    }
                }
                if(director.staged && director.agentId==i){
                    auto p=director.stage,d=director.facing;
                    transform=engine::pose(p.x,p.y,p.z,std::atan2(d.x,-d.y));
                }
                bool highlighted=(scene.hover==0 && obj.kind=="T0011") || (scene.hover==1 && obj.kind=="T0001");
                float glow=selected?.12f:highlighted?1.f:world.actors[i].active && !world.actors[i].goal?.06f:0;
                if(obj.visible) scene.draw(obj.kind,transform,glow,playback);
                if(obj.visible && enhanced && obj.kind=="T0001" && levels[current]!="MM.PUZ")
                    fx.tvLamp(view,transform,*scene.model(obj.kind));
            }
            if(enhanced){
                host->effects(fx.triangles);
                fx.render(*host,resources,view,*mission,scene);
                if(!fx.coronas.empty()) host->sprites(fx.blue,fx.coronas);
            }
            if(!enhanced && !mission->explosions().empty()){
                fx.particles=false;
                fx.render(*host,resources,view,*mission,scene);
            }
            if(cinematic) return;
            host->scaleOverlay(false);
            if(panel.screen==Screen::Game && !menu.open) hud->marker(toolbox,view,mission->state()==engine::Phase::Planning);
            if(debug || !toolbox.route.empty()) hud->wires(*mission,toolbox,objects,view);
            host->scaleOverlay(true);
            if(panel.screen==Screen::Game && !menu.open){
                auto fit=host->display();
                hud->contextMenu(toolbox,view,mission->state()==engine::Phase::Planning,fit.x,fit.y);
                hud->draw(levelName,*mission,toolbox,objects);
            }
        };
        auto soundtrack=[&](){
            int episode=levelName[0]=='M' && levelName[1]>='1' && levelName[1]<='4'?levelName[1]-'0':1;
            std::string bank=mission->state()==engine::Phase::Running?"GO":"BUILD";
            std::string track=muted?"off":bank+std::to_string(episode)+"LOOP.DDS";
            if(track==lastMusic) return;
            lastMusic=track;
            host->ambient(muted || sequence.ambience.empty()?hal::Bytes{}:
                          resources.get("Ambient.pac",sequence.ambience.c_str()),sequence.volume);
            auto data=muted?hal::Bytes{}:resources.get("Audio.pac",track.c_str());
            bool ok=host->music(data);
            std::printf("music=%s status=%s\n",track.c_str(),ok && (muted || data)?"ok":"unavailable");
        };
        Clock::time_point pauseStart=Clock::now();
        int fadeFrames=0;
        engine::FrameClock frames;
        const bool paced=host && ((!automatic && !tour && !verify.enabled && !showcase) || fpsProbe);
        auto swap=[&](){
            if(paced){
                frames.configure(profile.options.fps(),Clock::now());
                if(profile.options.v[hal::ShowFps]){
                    host->scaleOverlay(true);
                    hud->fps(frames.rate);
                }
                std::this_thread::sleep_until(frames.next);
            }
            host->present();
            if(paced) frames.presented(Clock::now());
        };
        auto present=[&](){
            if(!automatic && !tour && !showcase && fadeFrames<12)
                hud->fade(1.f-++fadeFrames/12.f);
            swap();
        };
        auto fadeOut=[&](){
            if(automatic || tour || showcase || verify.enabled) return;
            for(int i=1;i<=8;++i){
                drawScene();
                if(menu.open) hud->menu(menu,muted);
                else if(panel.screen!=Screen::Game) hud->panel(panel,levelName,muted,enhanced,objects);
                hud->fade(i/8.f);
                swap();
            }
            fadeFrames=0;
        };
        auto selectLevel=[&](std::string key,Screen screen){
            auto pos=std::find(levels.begin(),levels.end(),key);
            if(pos==levels.end()) throw std::runtime_error("Missing level "+key);
            page=int(pos-levels.begin())-current;
            if(!page) page=total;
            fadeOut();panel.show(screen);
        };

        // The story is authored as PUZ cameras, FIN actors and timed PCM.
        // Keep gameplay and save progress frozen while presenting a speech.
        auto playScene=[&](const std::vector<engine::Sequence::Clip>& clips){
            if(clips.empty() && !demo && !credits) return true;
            cinematic=true;
            auto begin=Clock::now();
            auto saved=director;
            host->music({});lastMusic.clear();
            unsigned index=0;
            bool skip=false;
            if(demo) mission->run();
            do{
                bool speech=index<clips.size();
                dialog=speech && clips[index].name.find("OGEL")!=std::string::npos;
                unsigned duration=credits?6000:demo?1200:clips[index].ticks;
                if(speech){
                    auto& line=clips[index];
                    bool ok=host->narration(line.pcm);
                    std::printf("scene %s ticks=%u audio=%d\n",line.name.c_str(),line.ticks,int(ok));
                }
                auto clock=Clock::now();
                unsigned prior=0;
                const engine::Shot* previousCredit=nullptr;
                const engine::Shot* currentCredit=nullptr;
                bool glide=false;
                for(reelTick=reel?std::min(75u,duration-1):0;reelTick<duration;){
                    auto input=host->poll();
                    if(input.quit) return false;
                    if(input.menu || input.activate || input.click || input.pad.hit(hal::South) ||
                       input.pad.hit(hal::Start) || input.pad.hit(hal::East)){skip=true;break;}
                    if(!dialog && !credits && !demo) director.active=false;
                    if(demo){
                        while(prior<reelTick){
                            mission->tick();director.update(orbit,*mission,objects,scene,true,{});++prior;
                        }
                        if(director.ready() && mission->state()!=engine::Phase::Running) break;
                    }else{
                        const engine::Shot* shot=nullptr;
                        if(credits && !orbit.cameras.shots.empty())
                            shot=&orbit.cameras.shots[orbit.cameras.shots.size()==1?0:1+(reelTick/300)%(orbit.cameras.shots.size()-1)];
                        else if(dialog) for(auto& s:orbit.cameras.shots)
                            if(s.tag=="OGEL_CAM"){shot=&s;break;}
                        if(shot){
                            director.active=true;
                            auto direction=shot->forward;
                            float fov=shot->fov;
                            if(dialog) for(auto& actor:objects) if(actor.kind=="B0001"){
                                direction=engine::Vec{actor.x,actor.y,actor.z+35}-shot->eye;
                                fov=std::clamp(14000.f/std::max(1.f,direction.length()),24.f,fov);
                            }
                            engine::Shot frame{shot->eye,direction.unit(),fov,{},{}};
                            if(credits){
                                if(currentCredit!=shot){
                                    previousCredit=currentCredit;
                                    currentCredit=shot;
                                    glide=previousCredit && orbit.clearFlight(previousCredit->eye,shot->eye);
                                }
                                if(glide) frame=engine::flight(*previousCredit,*shot,(reelTick%300)/40.f);
                            }else if(dialog){
                                // Keep the authored mount. Ease the lens toward the speaker.
                                engine::Shot wide=frame;
                                wide.fov=shot->fov;
                                frame=engine::flight(wide,frame,reelTick/45.f);
                            }
                            director.shot=engine::perspective(frame.eye,frame.forward,frame.fov,orbit.cameras.nearZ,orbit.cameras.farZ);
                        }
                    }
                    drawScene();
                    if(credits) hud->credits(1+reelTick/300);
                    else if(dialog){
                        host->scaleOverlay(true);
                        auto line=subtitles.at(clips[index].name,reelTick);
                        hud->subtitle(line);
                        if(reel) std::printf("subtitle %s bytes=%zu\n",clips[index].name.c_str(),line.size());
                    }
                    else if(speech && clips[index].name.find("LOAD_")!=std::string::npos){
                        host->scaleOverlay(true);
                        hud->caption(levelName);
                    }
                    if(reel) host->capture((levels[current]+(ending?"-ending":"-scene")+std::to_string(index)+".bmp").c_str());
                    swap();
                    if(verify.enabled && reelTick>=std::min(dialog?75u:(Verification::sample(levelName) || credits?45u:0u),duration-1)){
                        if(credits) verify.shot(*host,"credits");
                        else if(dialog) verify.shot(*host,clips[index].name+"-subtitle");
                        break;
                    }
                    if(reel) break;
                    if(!paced) std::this_thread::sleep_for(std::chrono::milliseconds(8));
                    reelTick=unsigned(std::chrono::duration<double>(Clock::now()-clock).count()*60);
                }
                host->narration({});
            }while(!skip && ++index<clips.size());
            director=saved;cinematic=dialog=false;
            start+=Clock::now()-begin;
            return true;
        };
        if(reel || ((credits || demo) && !automatic && !tour && !showcase)){
            if(!playScene(sequence.intro)) return 0;
            if(reel){
                ending=true;
                if(!sequence.outro.empty() && !playScene(sequence.outro)) return 0;
                std::printf("reel complete %s\n",levelName);
                return 0;
            }
            if(verify.enabled && credits) verify.returned=true;
            selectLevel("MM.PUZ",Screen::Headquarters);
        }
        start=Clock::now();
        while(!page && (!automatic || world.ticks<(shots?800u:300u))){
            if(!spoken && host && !automatic && !tour && !showcase && !menu.open && panel.screen==Screen::Game){
                spoken=true;
                if(!playScene(sequence.intro)) return 0;
                if(!sequence.intro.empty()) director.intro=180;
                explain();
            }
            hal::Input frameInput{};
            if(host){
                auto input=host->poll();
                const auto fit=host->display();
                if(verify.enabled){
                    verify.input(fit,input,panel.screen,menu.open,*hud,hq,scene,objects);
                    input.x*=fit.x;input.y*=fit.y;
                    if(panel.screen==Screen::Game && !verify.started && ++verify.plans==4){
                        verify.prepare(*mission,resources,objects,world.training,levelName);
                        input.activate=verify.started=true;
                    }
                }
                if(padPreview){
                    input.usingPad=true;
                    input.pad={};
                    if(!world.ticks) input.pad.pressed=1<<hal::RB;
                }
                if((!automatic && !tour) || padPreview){
                    bool browsing=menu.open || panel.screen!=Screen::Game;
                    if(!browsing) remap.prepare(input,profile.options);
                    gamepad.update(input,browsing,toolbox.selected>=0,!toolbox.route.empty() || toolbox.linkMode,
                                   mission->state()==engine::Phase::Running);
                    if(!browsing) remap.finish(input,profile.options);
                    hud->pad=input.usingPad;
                    if(input.usingPad && menu.open){
                        input.reset=input.pad.hit(hal::West);
                        if(input.pad.hit(hal::North)){selectLevel("MM.PUZ",Screen::Headquarters);break;}
                    }
                }
                if(input.quit) return automatic || tour?2:0;
                input.panX/=fit.lens;
                input.dragX/=fit.x;input.dragY/=fit.y;
                float worldX=input.x,worldY=input.y;
                input.x/=fit.x;input.y/=fit.y;
                if(panel.screen==Screen::Settings){
                    if(settings.update(input,profile,*host)){
                        if(verify.enabled) std::printf("settings tab=%d russian=%d\n",settings.tab,int(profile.russian));
                        host->configure(profile.options,profile.volume);
                        persist();
                    }
                    if(settings.exit){panel.show(Screen::Headquarters);continue;}
                    soundtrack();drawScene();hud->settings(settings,*host);present();

                    continue;
                }
                if(menu.open || panel.screen!=Screen::Game || input.usingPad) cameraDrag={};
                if(!automatic && !tour && !menu.open && panel.screen==Screen::Game){
                    auto helpBox=hud->objective?engine::Rect{178,8,796,92}:engine::Rect{15,12,139,31};
                    if(input.click && !debug && (hud->objective || mission->state()==engine::Phase::Planning) &&
                       helpBox.has((1+input.x)*576,(1-input.y)*360) &&
                       !hud->catalog.message(engine::Catalog::id(levelName)+" goal",profile.russian).empty()){
                        input.click=false;input.help=true;
                    }
                    if(input.help){
                        pinned=!hud->objective;
                        if(pinned) explain();
                        else {goalUntil=Clock::time_point::min();host->narration({});}
                    }
                    bool follow=director.automatic && mission->state()==engine::Phase::Running;
                    if(!input.usingPad && input.remove && input.rightClick) input.remove=false;
                    if(input.centerView && (follow || input.y<=1-600.f/360)) input.centerView=false;
                    if(input.reset && input.rotateKey && toolbox.selected>=0){
                        input.reset=false;input.rotate=true;
                    }
                    if(!input.usingPad && input.cycle && !follow){
                        input.preset=input.cycle;input.cycle=0;
                    }
                    int context=hud->contextHit(input.x,input.y);
                    if(context>=0 && input.click){
                        toolbox.contextAction(context);
                        input.click=false;
                        hud->cue(*host,"ButtonDownSound");
                    }
                    if(input.click && follow){
                        float x=576*(1+input.x),y=360*(1-input.y);
                        for(int n=0;n<int(orbit.agents.size());++n){
                            auto& unit=objects[orbit.agents[n]];
                            if(!hud->layout.box(unit.kind).has(x,y)) continue;
                            director.chase=true;director.wide=false;
                            input.cycle=n-orbit.agent;input.home=true;
                            input.click=false;
                            break;
                        }
                        if(hud->layout.box("ICam").has(x,y)){
                            director.wide=true;director.chase=false;input.click=false;
                        }
                    }
                    int oldHot=hud->hot;
                    hud->hot=hud->hit(input.x,input.y);
                    cameraDrag.update(input,hud->hot);
                    hud->pressed=cameraDrag.pressed;
                    if(input.preset) hud->cue(*host,"CameraDownSound");
                    else if(cameraDrag.feedback==1) hud->cue(*host,"CameraMovedSound");
                    if(!follow && input.pointerInside && !input.usingPad && cameraDrag.button<0 && !input.leftHeld && !input.click &&
                       !input.centerView && !input.orbit && !input.tilt && !input.panX && !input.panY &&
                       std::abs(worldX)<=1 && std::abs(worldY)<=1){
                        if(worldY>-.66f && std::abs(worldX)>.986f) input.dx=worldX>0?-1:1;
                        if(std::abs(worldY)>.982f) input.dy=worldY>0?-1:1;
                    }
                    if(hud->hot>=0 && oldHot!=hud->hot) hud->cue(*host,"ButtonOverSound");
                    if(input.click && hud->hot>=0){
                        if(!engine::CameraDrag::direction(hud->hot))
                            hud->cue(*host,!hud->hot?"GoStopSound":hud->hot==5?"InOutDownSound":
                                            hud->hot==6?"PivotDownSound":"ButtonDownSound");
                        input.click=false;
                        switch(hud->hot){
                        case 0:input.activate=true;break;
                        case 1:case 2:break; // CameraDrag already issued the preset once.
                        case 5:case 6:break; // CameraDrag consumes held motion.
                        case 7:hud->expanded=!hud->expanded;input.cancel=true;break;
                        case 3:input.director=true;break;
                        case 4:input.menu=true;break;
                        }
                    }
                }
                if(input.director){
                    if(director.automatic && director.active && mission->state()==engine::Phase::Running){
                        orbit.running=false;
                        orbit.setView(director.lastEye,director.lastDirection,director.lastFov);
                    }
                    director.automatic=!director.automatic;
                    director.wide=director.chase=false;
                    director.intro=180;
                    director.active=false;
                    orbit.tracking=false;
                }
                if(input.debug) debug=!debug;
                if(input.mute){muted=!muted;persist();}
                if(!automatic && !tour && !menu.open && panel.screen==Screen::Game && director.ready() &&
                   (mission->state()==engine::Phase::Complete || mission->state()==engine::Phase::Blocked)){
                    if(mission->state()==engine::Phase::Complete){
                        ending=true;
                        if(!playScene(sequence.outro)) return 0;
                        input={};
                    }
                    panel.show(mission->state()==engine::Phase::Complete?Screen::Victory:Screen::Failure);
                    pauseStart=Clock::now();
                }
                if(!automatic && !menu.open && panel.screen!=Screen::Game){
                    if(input.page && panel.screen!=Screen::Headquarters && panel.screen!=Screen::Settings){
                        fadeOut();page=input.page;panel.show(Screen::Brief);break;
                    }
                    auto state=panel.screen;
                    if(input.usingPad && input.menu && state!=Screen::Settings && state!=Screen::Headquarters){
                        selectLevel("MM.PUZ",Screen::Headquarters);break;
                    }
                    int previousSelection=panel.selected;
                    int pick=-1;
                    if(state==Screen::Headquarters){
#ifdef DESKTOP
                        if(input.click && engine::Rect{16,8,250,180}.has((1+input.x)*576,(1-input.y)*360)){
                            if(auto clip=hal::video(root/"lmiintro.avi")){
                                if(!hal::intro(*host,*clip,false)) return 0;
                                lastMusic.clear();
                            }
                            continue;
                        }
#endif
                        if(input.horizontal || input.vertical || input.zoom || input.click || input.scan ||
                           input.x!=hud->cursorX || input.y!=hud->cursorY || input.usingPad) idleSince=Clock::now();
                        if(!showcase && Clock::now()-idleSince>std::chrono::seconds(60)){
                            selectLevel("DEMO0"+std::to_string(1+demoIndex++%3)+".PUZ",Screen::Game);break;
                        }
                        if(input.horizontal || input.zoom)
                            hq.offset=std::clamp(hq.offset+.18f*(input.horizontal+input.zoom),-.54f,.54f);
                        if(input.vertical || input.cycle) panel.selected=(panel.selected+4+input.vertical+input.cycle)%4;
                        if(!input.usingPad && (input.click || input.x!=hud->cursorX || input.y!=hud->cursorY)){
                            hud->cursorX=input.x;hud->cursorY=input.y;
                            float x=(1+input.x)*576,y=(1-input.y)*360;
                            int target=hud->layout.home(x,y);
                            if(target<0) target=hq.pick(scene,objects,worldX/fit.lens,worldY);
                            if(target>=0) panel.selected=target;
                            if(input.click) pick=target;
                        }
                        if(input.activate) pick=panel.selected;
                    }else if(state==Screen::Victory || state==Screen::Failure){
                        bool won=state==Screen::Victory;
                        int count=won?3:2;
                        panel.selected=(panel.selected+count+input.vertical+input.cycle)%count;
                        for(int j=0;j<count;++j){
                            auto name=std::string(won?"MenuRewardAdventureGroup/":"MenuAbortGroup/")+hud->resultButton(won,j);
                            if((input.click || input.x!=hud->cursorX || input.y!=hud->cursorY) &&
                               hud->layout.box(name).has((input.x+1)*576,(1-input.y)*360)){
                                panel.selected=j;
                                if(input.click) pick=j;
                            }
                        }
                        hud->cursorX=input.x;hud->cursorY=input.y;
                        if(input.activate) pick=panel.selected;
                        if(!won && pick==1) pick=2;
                    }else pick=panel.pick(input,int(panel.buttons(muted,enhanced,profile.russian,profile.volume).size()));
                    if(pick>=0) hud->cue(*host,"MenuChoiceDownSound");
                    else if(previousSelection!=panel.selected) hud->cue(*host,"ButtonOverSound");
                    if(state==Screen::Headquarters){
                        if(pick==0){selectLevel("M0010.PUZ",Screen::Brief);break;}
                        if(pick==1) input.menu=true;
                        else input.menu=false;
                        if(pick==2){panel.show(Screen::Settings);continue;}
                        if(pick==3) return 0;
                    }else{
                        if(pick==2){selectLevel("MM.PUZ",Screen::Headquarters);break;}
                        if(state==Screen::Victory && pick==0){
                            if(verify.enabled) std::printf("won %s stars=%zu\n",levelName,profile.stars.size());
                            if(sequence.endGame){selectLevel("CREDITS.PUZ",Screen::Game);break;}
                            auto next=engine::successor(levels,levelName);
                            selectLevel(next,next=="MM.PUZ"?Screen::Headquarters:Screen::Brief);break;
                        }
                        if(state==Screen::Brief && pick==1) input.menu=true;
                        else if(input.reset || pick==0 || pick==1){
                            fadeOut();
                            mission->reset();
                            world.ticks=0;
                            if(!input.reset && pick==1 && state==Screen::Victory) mission->run();
                            panel.show(Screen::Game);
                            start=Clock::now();
                            input={};
                        }
                    }
                    if(!input.menu){
                        soundtrack();
                        drawScene();
                        if(panel.screen!=Screen::Game) hud->panel(panel,levelName,muted,enhanced,objects);
                        if(verify.enabled){
                            if(state==Screen::Headquarters && verify.returned && verify.frames==12){
                                verify.shot(*host,"final");
                                return profile.stars.size()==51?0:4;
                            }
                            if(state==Screen::Headquarters && verify.frames==14){
                                hud->pointer();
                                verify.shot(*host,"hq");
                            }
                            if(panel.screen==Screen::Brief && Verification::sample(levelName)) verify.shot(*host,levels[current]+"-brief");
                        }
                        if(showcase){
                            if(state==Screen::Headquarters && !showcaseTick){
                                host->capture("hq.bmp");present();showcaseTick=385;continue;
                            }
                            if(state==Screen::Headquarters){host->capture("hq-motion.bmp");
                                settings.row=10;settings.capture=true;
                                drawScene();hud->settings(settings,*host);host->capture("settings.bmp");
                                selectLevel("M1010.PUZ",Screen::Brief);}
                            else {
                                host->capture("brief.bmp");
                                for(auto test:{Screen::Victory,Screen::Failure}){
                                    panel.show(test);drawScene();hud->panel(panel,levelName,muted,enhanced,objects);
                                    host->capture(test==Screen::Victory?"victory.bmp":"failure.bmp");
                                }
                                menu.story=1;drawScene();hud->menu(menu,muted);host->capture("story.bmp");
                                present();return 0;
                            }
                            present();break;
                        }
                        present();

                        continue;
                    }
                }
                if(!automatic && (input.menu || menu.open)){
                    if(!menu.open) pauseStart=Clock::now();
                    auto previousCursor=menu.cursor;int previousStory=menu.story;
                    if(menu.story && Clock::now()>=storyNext && !input.menu && !input.click && !input.horizontal)
                        input.activate=true;
                    auto action=menu.input(input,current);
                    if(menu.story && previousStory!=menu.story){
                        auto voice=std::string("BRIEFING")+(menu.story<10?"0":"")+std::to_string(menu.story)+"_EN.DDS";
                        auto sound=resources.get("Locale_en.pac",voice.c_str());
                        host->narration(sound);
                        unsigned ms=sound && sound.size>18?(sound.size-18)*1000ull/44100:6000;
                        storyNext=Clock::now()+std::chrono::milliseconds(ms+500);
                    }
                    if(previousStory && !menu.story) host->narration({});
                    if(input.menu) hud->cue(*host,menu.open?"MenuAppearSound":"MenuDisappearSound");
                    else if(input.click || input.activate) hud->cue(*host,"MenuChoiceDownSound");
                    else if(menu.cursor!=previousCursor) hud->cue(*host,"ButtonOverSound");
                    if(action==engine::Menu::Action::Quit) return 0;
                    if(action==engine::Menu::Action::Restart || action==engine::Menu::Action::Choose){
                        fadeOut();
                        panel.show(action==engine::Menu::Action::Choose?Screen::Brief:
                                   levels[current]=="MM.PUZ"?Screen::Headquarters:Screen::Game);
                        page=action==engine::Menu::Action::Restart?total:menu.choice()-current;
                        if(!page) page=total;
                        break;
                    }
                    if(menu.open){
                        soundtrack();
                        drawScene();
                        hud->menu(menu,muted);
                        if(verify.enabled) verify.shot(*host,"missions");
                        present();

                        continue;
                    }
                    if(panel.screen!=Screen::Game) continue;
                    start+=Clock::now()-pauseStart;
                    input={};worldX=worldY=0;
                }
                bool overRack=std::abs(input.x)<=1 && input.y>=-1 && input.y<=1-611.f/360;
                if(overRack){
                    float x=(1+input.x)*576,y=(1-input.y)*360;
                    bool card=hud->rack && x>=249 && x<897 && y>=611 && y<709;
                    if(card){input.x=(x-249)/324-1;input.y=-.9f;}
                    else {
                        if(input.click && y>=628 && y<670){
                            if(hud->rack && x>=898 && x<934 && mission->inventory().size()>engine::Toolbox::perPage)
                                toolbox.selected=toolbox.first()+9<int(mission->inventory().size())?toolbox.first()+9:0;
                        }
                        input.click=input.remove=input.rotate=false;
                        input.y=-.75f;
                    }
                }else {input.x=worldX;input.y=worldY;}
                if(input.page && !automatic){fadeOut();page=input.page;break;}
                {
                    if(input.reset) mission->reset();
                    if(world.training && !input.usingPad && input.click && mission->state()==engine::Phase::Planning){
                        float x=(worldX/fit.x+1)*576,y=(1-worldY/fit.y)*360;
                        float top=hud->objective?106.f:65.f;
                        if(x>=18 && x<548 && y>=top && y<top+39){
                            input.click=false;
                            input.activate=mission->lessonReady();
                        }
                    }
                    if(!automatic){
                        auto action=input;
                        toolbox.rackInput=overRack;
                        toolbox.lens=fit.lens;
                        int previous=toolbox.selected;
                        if(input.slot || (input.cycle && input.usingPad && mission->state()==engine::Phase::Planning)) hud->expanded=true;
                        toolbox.handle(action,fit.projectView(director.active?director.shot:orbit.view()));
                        if(previous>=0 && toolbox.selected<0 && hud->hot!=7) hud->expanded=false;
                        if(previous!=toolbox.selected && toolbox.selected>=0) hud->cue(*host,"MouseSelectSound");
                        rejected=toolbox.invalid && (input.click || input.put);
                    }
                    if(input.activate){
                        if(mission->state()==engine::Phase::Planning) mission->run();
                        else mission->reset();
                    }
                }
                if(mission->state()==engine::Phase::Running && !pinned && goalUntil!=Clock::time_point::min()){
                    goalUntil=Clock::time_point::min();
                    host->narration({});
                }
                frameInput=input;
                auto previewInput=input;
                if(overRack){input.x=worldX;input.y=worldY;}
                auto cameraInput=input;
                cameraInput.x/=fit.lens;
                orbit.step(cameraInput,objects,director.automatic && mission->state()==engine::Phase::Running);
                int lastHover=toolbox.hover;
                toolbox.preview(previewInput,fit.projectView(director.active?director.shot:orbit.view()));
                if(toolbox.hover>=0 && toolbox.hover!=lastHover) hud->cue(*host,"ButtonOverSound");
                hud->cursorX=input.x;hud->cursorY=input.y;
            }
            {
                const auto before=mission->state();
                mission->tick();
                if(host) for(unsigned id=0;id<objects.size();++id){
                    if(objects[id].kind.rfind("T001",0)!=0) continue;
                    auto actor=mission->displayed(id);
                    auto motion=actor.playback.motion;
                    using engine::Motion;
                    if(actor.playback.tick || (motion!=Motion::Impact && motion!=Motion::Fall &&
                       motion!=Motion::Water && motion!=Motion::Magma && motion!=Motion::Foliage &&
                       motion!=Motion::Goo && motion!=Motion::Zap)) continue;
                    auto model=scene.model(actor.kind);
                    if(!model) continue;
                    auto it=model->voices.find(motion);
                    if(it==model->voices.end()) continue;
                    auto voice=resources.get("Audio.pac",it->second.c_str());
                    if(voice) host->play(voice);
                }
                if(host) director.update(orbit,*mission,objects,scene,tour,frameInput);
                if(!savePath.empty() && before==engine::Phase::Running &&
                   mission->state()==engine::Phase::Complete && profile.award(levelName)) persist();
                for(unsigned i=0;i<samples.size();++i){
                    auto cue=engine::Cue(i);
                    if(!mission->consume(cue) && !(rejected && cue==engine::Cue::Invalid)) continue;
                    bool played=host && host->play(samples[i]);
                    std::printf("tick=%u cue=%s audio=%s\n",unsigned(world.ticks),sampleNames[i].c_str(),
                                headless?"headless":played?"ok":"unavailable");
                }
            }
            auto tickEnd=start+std::chrono::nanoseconds(world.ticks*1000000000LL/60);
            if(paced){
                auto now=Clock::now();
                if(now>tickEnd+std::chrono::milliseconds(150)){
                    start+=now-tickEnd;
                    tickEnd=now;
                }
                frames.configure(profile.options.fps(),now);
                soundtrack();
                // Render only deadlines belonging to this tick. At high rates
                // present additional views without polling or advancing physics.
                while(frames.next<tickEnd && Clock::now()<tickEnd){
                    std::this_thread::sleep_until(frames.next);
                    drawScene();
                    present();
                }
                if(fpsProbe && world.ticks==180){
                    std::printf("FPS limit=%d measured=%u ticks=%u elapsed=%.3f\n",
                        frames.limit,frames.rate,world.ticks,std::chrono::duration<double>(Clock::now()-start).count());
                    return 0;
                }
            }else if(host){
                if(verify.enabled && verify.started && world.ticks%(Verification::sample(levelName)?20:150) && director.elapsed!=director.closeStart+32) continue;
                soundtrack();
                drawScene();
                if(verify.enabled && Verification::sample(levelName)){
                    if(!verify.started && verify.plans==3){
                        goalUntil=Clock::time_point::min();
                        for(unsigned j=0;j<mission->inventory().size();++j){
                            toolbox.selected=int(j);
                            auto p=toolbox.anchor(orbit.view());
                            if(!p.valid || std::abs(p.x)>.83f || std::abs(p.y)>.62f) continue;
                            drawScene();
                            if(hud->popup.w>0){verify.shot(*host,levels[current]+"-context");break;}
                        }
                        toolbox.selected=-1;
                    }
                    if(mission->state()==engine::Phase::Complete && director.elapsed==director.closeStart+32)
                        verify.shot(*host,levels[current]+"-victory");
                }
                if(tour && !visited && world.ticks==3){
                    menu.filter(0,current);
                    hud->menu(menu,muted);
                    host->capture("menu.bmp");
                }
                if(checkWorld && world.ticks==2){
                    if(!padPreview){
                        // Sample the four camera icons independently of their hit boxes.
                        for(auto [u,id]:{std::pair{.3355f,1},std::pair{.44175f,5},
                                         std::pair{.544f,6},std::pair{.6445f,2}}){
                            if(hud->hit(2*u-1,-.784f)!=id){
                                std::printf("Camera control %d missed at %.3f\n",id,u);
                                return 3;
                            }
                        }
                    }
                    // The central half of these fixtures contains platforms at
                    // gameplay depth. Sky, HUD and clear pixels must not count.
                    auto v=host->display().projectView(orbit.view());
                    for(float value:v) if(!std::isfinite(value)) return 3;
                    if(orbit.authoredStart && !padPreview){
                        auto startEye=orbit.cameras.shots[orbit.presets[orbit.initial]].eye;
                        if((orbit.eye()-startEye).length()>.05f)
                            throw std::runtime_error("Planning camera is not at its PUZ mount");
                    }
                    float fraction=host->depthCoverage(0.f,.9995f);
                    std::printf("world coverage %s = %.4f, camera %.4f %.4f %.4f\n",
                                levelName,fraction,v[0],v[12],v[13]);
                    host->capture((std::string(levelName)+(padPreview?"-pad.bmp":".bmp")).c_str());
                    if(fraction<=.05f) return 3;
                    if(!padPreview){
                        pinned=true;
                        std::printf("objective %s audio=%d\n",levelName,int(objectiveVoice && host->narration(objectiveVoice)));
                        drawScene();
                        host->capture((std::string(levelName)+"-objective.bmp").c_str());
                        pinned=false;
                        for(unsigned j=0;j<mission->inventory().size();++j){
                            toolbox.selected=int(j);
                            auto p=toolbox.anchor(v);
                            if(p.valid && std::abs(p.x)<.78f && std::abs(p.y)<.56f){
                                hal::Input hover{};
                                hover.x=p.x;hover.y=p.y;
                                toolbox.preview(hover,v);
                                drawScene();
                                host->capture((std::string(levelName)+"-context.bmp").c_str());
                                break;
                            }
                        }
                        toolbox.selected=-1;
                        toolbox.hint=0;
                        drawScene(); // Restore camera controls after the context preview.
                    }
                    if(!padPreview){
                        if(orbit.presets.size()>1){
                            auto saved=orbit;
                            for(unsigned j=0;j<orbit.presets.size();++j){
                                orbit.change(1);
                                orbit.transition=0;
                                auto mount=orbit;
                                for(int sign:{-1,1}){
                                    orbit=mount;
                                    hal::Input drag{};
                                    drag.dolly=sign*3200.f;
                                    for(int k=0;k<3;++k){
                                        auto prior=orbit.eye();
                                        orbit.step(drag,objects,false);
                                        auto eye=orbit.eye();
                                        if(!std::isfinite(eye.length()) || (eye-orbit.bounded(eye)).length()>.01f ||
                                           !orbit.clearPath(prior,eye)) throw std::runtime_error("Camera escaped during dolly");
                                    }
                                }
                                orbit=mount;
                                drawScene();
                                host->capture((std::string(levelName)+"-mount"+std::to_string(orbit.current)+".bmp").c_str());
                            }
                            orbit=saved;
                            for(int direction:{-1,1}){
                                hal::Input press{};
                                press.click=press.leftHeld=true;
                                press.x=2*(direction<0?.3355f:.6445f)-1;
                                press.y=-.784f;
                                hud->hot=hud->hit(press.x,press.y);
                                cameraDrag.update(press,hud->hot);
                                if(press.preset!=direction || cameraDrag.pressed!=hud->hot) throw std::runtime_error("Camera arrow hit failed: "+std::to_string(hud->hot));
                                hud->pressed=cameraDrag.pressed;
                                orbit.step(press,objects,false);
                                for(int step=0;step<17;++step) orbit.step({},objects,false);
                                auto& expected=orbit.cameras.shots[orbit.presets[orbit.current]];
                                if((orbit.eye()-expected.eye).length()>.01f ||
                                   (orbit.forward()-expected.forward).length()>.01f) throw std::runtime_error("Camera preset mismatch");
                                drawScene();
                                host->capture((std::string(levelName)+(direction<0?"-prev.bmp":"-next.bmp")).c_str());
                            }
                            if(orbit.current!=saved.current) return 3;
                            orbit=saved;hud->hot=hud->pressed=-1;
                        }
                        hal::Input turn{};
                        turn.held=1;
                        for(int tick=0;tick<45;++tick) orbit.step(turn,objects,false);
                        for(int tick=0;tick<60;++tick) orbit.step({},objects,false);
                        auto rotated=orbit.view();
                        float dot=v[0]*rotated[0]+v[4]*rotated[4];
                        if(std::abs(dot)>.02f*std::hypot(v[0],v[4])*std::hypot(rotated[0],rotated[4])) return 3;
                        drawScene();
                        host->capture((std::string(levelName)+"-yaw.bmp").c_str());
                        if(host->depthCoverage(0.f,.9995f)<=.05f) return 3;
                    }
                    return 0;
                }
                if(tour && !visited && world.ticks==2) host->capture("planning.bmp");
                if(impactTest && mission->state()==engine::Phase::Blocked){
                    auto id=mission->collided();
                    if(id>=objects.size() || mission->open() || mission->displayed(id).playback.motion!=engine::Motion::Impact) return 4;
                    if(director.elapsed==4) host->capture("impact.bmp");
                    if(director.ready()){
                        std::printf("impact at %.1f %.1f before failure\n",objects[id].x,objects[id].y);
                        return 0;
                    }
                }else if(fallTest && mission->state()==engine::Phase::Blocked){
                    if(mission->fallen()>=objects.size() || mission->open()) return 4;
                    if(director.elapsed==9) host->capture("balance.bmp");
                    if(director.elapsed==50) host->capture("immersion.bmp");
                    if(director.elapsed==30) host->capture("fall.bmp");
                    if(director.ready()){
                        panel.show(Screen::Failure);
                        drawScene();hud->panel(panel,levelName,muted,enhanced,objects);
                        host->capture("abort.bmp");
                        std::printf("fall sequence complete at %u\n",world.ticks);
                        return 0;
                    }
                }
                if(blastTest && !mission->explosions().empty()){
                    const auto& b=mission->explosions().front();
                    auto age=world.ticks-b.tick;
                    if(age==0 || age==10 || age==24 || age==40)
                        host->capture(("blast-"+std::to_string(age)+".bmp").c_str());
                }
                if(blastTest && world.ticks==200){
                    std::printf("blast frames=%u\n",fx.explosionFrames);
                    return fx.explosionFrames==4095 && mission->explosions().empty()?0:3;
                }
                if(smoke && !fallTest && world.ticks==1) host->capture("frame.bmp");
                if(smoke && !fallTest && world.ticks==54) host->capture("run.bmp");
                if(shots && world.ticks==95) host->capture("simulation.bmp");
                if(shots && mission->state()==engine::Phase::Complete){
                    if(director.elapsed==director.closeStart+32) host->capture("victory-shot.bmp");
                    if(director.ready()){host->capture("opened.bmp");
                        std::printf("directed sequence complete at %u\n",world.ticks);
                        return 0;}
                }
                if(smoke && world.ticks==270) host->capture("finish.bmp");
                present();
                if(tour && world.ticks==5){
                    if(missing) return 2;
                    if(++visited>=(full?total:5)){std::printf("GL scenes=%d\n",visited);return 0;}
                    page=1;break;
                }
            }
            if(!verify.enabled) std::this_thread::sleep_until(tickEnd);
        }
        if(page){
            if(host) host->narration({});
            current=(current+page+total)%total;
            if(!tour && !audit && levels[current]=="MM.PUZ") panel.show(Screen::Headquarters);
            continue;
        }
        bool complete=mission->state()==engine::Phase::Complete;
        std::printf("ticks=%u door=%d complete=%d elapsed=%.3f\n",unsigned(world.ticks),
                    int(mission->open()),int(complete),std::chrono::duration<double>(Clock::now()-start).count());
        return fallTest || (automatic && world.ticks!=300) ? 2:0;
    }
} catch(const std::exception& e){
    std::fprintf(stderr,"%s\n",e.what());
    return 1;
}
