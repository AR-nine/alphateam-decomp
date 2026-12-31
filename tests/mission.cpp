#include "engine/toolbox.hpp"
#include "engine/sequence.hpp"
#include "hal/host.hpp"
#include <cstdio>
#include <sstream>
#include <string>
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"Failed at %d: %s\n",__LINE__,#x);return 1;} } while(false)

int main(int argc,char** argv){
    using engine::Motion;
    // A ladder breaks a walk into level approach, vertical climb and level exit.
    for(int dir:{-1,1}){
        int z=dir<0?144:0;
        std::string data="PUZVER 1\nT0011;a;0;0;"+std::to_string(z)+";0;0;0;1;S;Solver;x;\n"
            "OG0040;l;0;-80;0;0;0;0;1;\nU0179;b;0;-160;"+std::to_string(144-z)+";0;0;0;1;\n";
        auto w=std::make_unique<engine::World>();
        CHECK(w->parse({reinterpret_cast<const uint8_t*>(data.data()),uint32_t(data.size())}));
        std::vector<engine::Instance> list;
        for(unsigned i=0;i<w->count;++i) list.emplace_back(w->actors[i]);
        engine::Mission route(*w,list);
        route.run();
        unsigned climbed=0;
        for(int tick=0;tick<100;++tick){
            float last=list[0].z;
            route.tick();
            if(route.displayed(0).playback.motion!=(dir>0?Motion::ClimbUp:Motion::ClimbDown)) continue;
            CHECK(std::abs(list[0].y+80)<.01f && (list[0].z-last)*dir>0);
            ++climbed;
        }
        CHECK(climbed>30 && list[0].z==144-z && list[0].y==-160);
    }
    {
        std::string data="PUZVER 1\nT0011;a;0;0;0;0;0;0;1;S;Solver;x;\n"
            "U0027;pad;0;-80;0;0;0;0;1;\nU0179;b;0;-240;0;0;0;0;1;\nU0179;c;0;-400;0;0;0;0;1;\n";
        auto w=std::make_unique<engine::World>();
        CHECK(w->parse({reinterpret_cast<const uint8_t*>(data.data()),uint32_t(data.size())}));
        std::vector<engine::Instance> list;
        for(unsigned i=0;i<w->count;++i) list.emplace_back(w->actors[i]);
        engine::Mission route(*w,list);
        route.run();
        bool launched=false,landed=false,resumed=false;
        for(int tick=0;tick<90;++tick){
            route.tick();
            auto clip=route.displayed(0).playback.motion;
            launched|=clip==Motion::Launch && list[0].z>60;
            landed|=launched && clip==Motion::Land && list[0].z==0;
            resumed|=landed && clip==Motion::Run;
        }
        CHECK(resumed);
    }
    // Synthetic layout using the same roles as M1010. Local integration reads the real PUZ.
    std::string source="PUZVER 1\n";
    auto add=[&](std::string id,int x,int y,std::string props){
        source+=id+";obj;"+std::to_string(x)+";"+std::to_string(y)+";0;0;0;0;1;"+props+"\n";
    };
    add("U0179",0,-60,"");
    add("U0179",0,60,"");
    add("OG0019A",-180,0,"S;Goal;x;S;Tagname;door;");
    source+="T0011;solver;90;60;0;1.5708;0;0;1;S;Solver;x;\n";
    add("OG0019B",-120,-60,"S;Activate;panel;");
    add("OG0004",-180,-60,"S;Activate;door;S;Tagname;panel;");
    hal::Bytes level{reinterpret_cast<const uint8_t*>(source.data()),uint32_t(source.size())};
    std::unique_ptr<hal::Storage> disk;
    if(argc>1){
        disk=hal::mount(argv[1]);
        auto archive=disk->read("Etc.pac");
        auto local=disk->read("OGEL_RU.SUB");
        engine::Subtitles subtitles(local);
        unsigned dialogue=0;
        for(auto id:{"M1010","M1080","M2010","M2100","M3010","M3060","M3100","M4010","M4070"}){
            auto data=hal::member(archive,(std::string(id)+".PUZ").c_str());
            CHECK(data);
            engine::Sequence queue({*disk},data,id);
            CHECK(queue.volume>0 && hal::member(disk->read("Ambient.pac"),queue.ambience.c_str()));
            CHECK(queue.endGame==(std::string(id)=="M4070"));
            for(auto bank:{&queue.intro,&queue.outro}) for(auto& clip:*bank){
                CHECK(clip.ticks>0);
                if(clip.name.find("OGEL")!=std::string::npos){
                    ++dialogue;
                    CHECK((bank==&queue.intro)==(clip.name.find("OGEL1_")!=std::string::npos));
                    if(local){
                        CHECK(!subtitles.at(clip.name,0).empty());
                        auto& cues=subtitles.tracks.at(clip.name);
                        CHECK(cues.size()>=2 && cues.rbegin()->first<clip.ticks);
                        for(auto& cue:cues) CHECK(subtitles.at(clip.name,cue.first)==cue.second);
                    }
                }
            }
        }
        CHECK(dialogue==12);
        for(unsigned lesson=1;lesson<=4;++lesson){
            auto key="M00"+std::to_string(lesson)+"0.PUZ";
            auto w=std::make_unique<engine::World>();
            CHECK(w->parse(hal::member(archive,key.c_str())) && w->training==lesson);
            std::vector<engine::Instance> list;
            for(unsigned i=0;i<w->count;++i) list.emplace_back(w->actors[i]);
            engine::Scene lessonScene({*disk},nullptr);
            for(auto& o:list){
                if(o.kind=="CU0001" || o.kind=="CU0003") o.visible=false;
                if(o.visible) lessonScene.load(o.kind);
            }
            engine::Mission m(*w,list,&lessonScene);
            if(lesson==2){
                engine::Scene scene({*disk},nullptr);
                unsigned lift=w->count,button=w->count;
                for(unsigned i=0;i<w->count;++i){
                    if(list[i].visible) scene.load(list[i].kind);
                    if(list[i].kind=="U0188") lift=i;
                    if(list[i].kind=="U0045") button=i;
                }
                CHECK(lift<w->count && button<w->count);
                auto copy=std::make_unique<engine::World>(*w);
                auto placed=list;
                engine::Mission plan(*copy,placed,&scene);
                // 60 units apart clears the old center check, but intersects the outlet.
                CHECK(plan.hasFloor(-10,-40,0));
                CHECK(!plan.canPlace(button,-10,-40,0));
                CHECK(!plan.place(button,-10,-40,0) && placed[button].y==80);
                CHECK(plan.place(button,-10,0,0));
                CHECK(!plan.place(lift,-10,-60,0) && placed[lift].y==-100);
                CHECK(plan.store(lift));
                CHECK(plan.place(button,-10,-40,0));
                CHECK(!plan.place(lift,-10,-100,0) && !placed[lift].visible);
                CHECK(plan.place(button,60,-100,0));
                CHECK(plan.place(lift,-10,-100,0));
                float before=placed[lift].angle;
                CHECK(!plan.select(lift));
                plan.reset();
                CHECK(placed[lift].angle==before);
                CHECK(plan.select(lift,3));
            }
            if(lesson>1){
                m.run();CHECK(m.state()==engine::Phase::Planning);
                const char* routes[]={"","","U0045 U0188","U0175 U0204","U0078 U0074 U0027"};
                std::vector<unsigned> ids;
                std::istringstream path(routes[lesson]);
                std::string k;
                while(path>>k) for(unsigned i=0;i<w->count;++i) if(list[i].kind==k) ids.push_back(i);
                CHECK(m.connect(ids) && m.lessonReady());
            }
            m.run();
            CHECK(m.state()==engine::Phase::Running);
            for(int t=0;t<300;++t){
                m.tick();
                if(lesson>=3){
                    auto motor=std::find_if(list.begin(),list.end(),[](auto& o){return o.kind=="U0175";});
                    auto actor=std::find_if(list.begin(),list.end(),[](auto& o){return o.kind.rfind("T001",0)==0;});
                    CHECK(motor!=list.end() && actor!=list.end());
                    CHECK(motor->x-actor->x>=54);
                    if(m.state()==engine::Phase::Complete) CHECK(motor->x-actor->x<65);
                }
                if(lesson==2){
                    auto actor=std::find_if(list.begin(),list.end(),[](auto& o){return o.kind=="T0012";});
                    CHECK(actor!=list.end() && actor->x<=-57.99f);
                    if(m.state()==engine::Phase::Complete) CHECK(std::abs(actor->x+58)<.01f);
                }
            }
            std::printf("%s lesson=%u state=%d\n",key.c_str(),lesson,int(m.state()));
            CHECK(m.state()==engine::Phase::Complete && !m.consume(engine::Cue::Fail));
        }
        level=hal::member(archive,"M1010.PUZ");
    }
    engine::World world{};
    CHECK(world.parse(level));
    if(disk) CHECK(world.count==12);
    std::vector<engine::Instance> objects;
    for(unsigned i=0;i<world.count;++i) objects.emplace_back(world.actors[i]);
    if(disk){
        auto model=engine::parseModel(hal::member(disk->read("Fin.pac"),"T0011.FIN"));
        CHECK(model.animate);
        auto rest=model.batches;
        auto changed=[&](){
            unsigned count=0;
            for(auto& [key,batch]:model.batches){
                auto& v=rest.at(key).vertices;
                for(size_t i=0;i<v.size();++i){
                    auto& p=batch.vertices.at(i);
                    if(p.x!=v[i].x || p.y!=v[i].y || p.z!=v[i].z) ++count;
                }
            }
            return count;
        };
        for(auto name:{"T0001.FIN","T0011.FIN"}){
            model=engine::parseModel(hal::member(disk->read("Fin.pac"),name));
            CHECK(model.animate);
            rest=model.batches;
            model.animate(model,{engine::Motion::Idle,0});
            CHECK(changed()>30);
            rest=model.batches;
            model.animate(model,{engine::Motion::Fidget,55});
            CHECK(changed()>30);
            rest=model.batches;
            model.animate(model,{engine::Motion::Fidget,75});
            CHECK(changed()>30);
        }
        model.animate(model,{engine::Motion::Run,6});
        CHECK(changed()>100);
        rest=model.batches;
        model.animate(model,{engine::Motion::Run,30});
        CHECK(changed()==0);
        model.animate(model,{engine::Motion::Press,8});
        CHECK(changed()>100);
    }
    engine::Mission m(world,objects);
    unsigned lower=world.count,agent=world.count;
    for(unsigned i=0;i<world.count;++i){
        if(world.actors[i].solver) agent=i;
        if(objects[i].kind=="U0179" && (lower==world.count || objects[i].y<objects[lower].y)) lower=i;
    }
    CHECK(agent<world.count && lower<world.count);
    CHECK(m.inventory().size()==2 && !m.store(agent));
    auto original=objects[lower];
    CHECK(m.store(lower) && !objects[lower].visible && !m.store(lower));
    CHECK(!m.place(lower,objects[agent].x,objects[agent].y,objects[agent].z));
    CHECK(m.place(lower,original.x+80,original.y,original.z));
    m.run();
    CHECK(!m.store(lower));
    m.reset();
    CHECK(objects[lower].x==original.x+80);
    CHECK(m.place(lower,original.x,original.y,original.z));
    using engine::Phase;
    using engine::Cue;
    CHECK(m.state()==Phase::Planning && !m.open());
    m.select(m.panelIndex());
    CHECK(m.consume(Cue::Click));
    m.tick();
    CHECK(!world.actors[m.doorIndex()].active);
    m.tick();
    CHECK(m.consume(Cue::Door) && !m.open());
    for(int i=0;i<29;++i) m.tick();
    CHECK(m.open() && m.state()==Phase::Planning);
    m.run();
    CHECK(!world.solved && !m.open());
    m.select(lower);
    for(int i=0;i<300;++i) m.tick();
    CHECK(m.state()==Phase::Blocked && !m.open() && !world.solved);
    m.reset();
    m.select(lower);
    CHECK(m.consume(Cue::Rotate));
    m.run();
    int button=0,door=0,arrived=0;
    for(int tick=1;tick<=300;++tick){
        m.tick();
        if(m.consume(Cue::Button)) button=tick;
        if(m.consume(Cue::Door)) door=tick;
        if(!arrived && m.state()==Phase::Complete) arrived=tick;
    }
    CHECK(button>0 && door==button+3 && arrived>door+29);
    CHECK(m.state()==Phase::Complete && world.solved && m.open());
    CHECK(objects[agent].y==objects[m.doorIndex()].y);
    std::printf("button=%d door=%d complete=%d\n",button,door,arrived);
    if(disk){
        auto puzzle=std::make_unique<engine::World>();
        CHECK(puzzle->parse(hal::member(disk->read("Etc.pac"),"M1020.PUZ")));
        std::vector<engine::Instance> list;
        for(unsigned i=0;i<puzzle->count;++i) list.emplace_back(puzzle->actors[i]);
        engine::Scene scene({*disk},nullptr);
        {
            auto device=std::make_unique<engine::World>();
            CHECK(device->parse(hal::member(disk->read("Etc.pac"),"M2080_SOLVED.PUZ")));
            std::vector<engine::Instance> actors;
            for(unsigned i=0;i<device->count;++i) actors.emplace_back(device->actors[i]);
            engine::Mission fuse(*device,actors);
            bool checked=false;
            for(unsigned i=0;i<device->count;++i){
                auto parent=device->actors[i].parent;
                if(actors[i].kind!="T0015" || parent>=device->count || actors[parent].kind!="U0022") continue;
                device->actors[parent].active=true;
                device->actors[parent].age=10;
                CHECK(fuse.displayed(i).playback.motion==Motion::Gadget);
                fuse.reset();
                CHECK(fuse.displayed(i).playback.motion==Motion::Idle);
                checked=true;
            }
            CHECK(checked);
        }
        scene.load("E1010");
        scene.load("U0179");
        auto& chevron=scene.model("U0179")->flips.at("CHEV00.TGA");
        CHECK(chevron.names.size()==7 && chevron.names[4]==chevron.names[6]);
        CHECK(chevron.index(0)==0 && chevron.index(32)==1 && chevron.index(224)==0);
        CHECK(scene.model("E1010")->flips.at("FIR00.TGA").names.size()==6);
        {
            auto stock=std::make_unique<engine::World>();
            CHECK(stock->parse(hal::member(disk->read("Etc.pac"),"M1010.PUZ")));
            std::vector<engine::Instance> original;
            for(unsigned i=0;i<stock->count;++i) original.emplace_back(stock->actors[i]);
            engine::Mission impact(*stock,original,&scene);
            impact.run();
            for(int i=0;i<200 && impact.collided()==stock->count;++i) impact.tick();
            auto id=impact.collided();
            CHECK(id<stock->count && impact.fallen()==stock->count && !impact.open());
            CHECK(original[id].y<-320 && original[id].y>-370);
            CHECK(impact.displayed(id).playback.motion==Motion::Impact);
            for(int i=0;i<10;++i) impact.tick();
            CHECK(impact.displayed(id).y>original[id].y);
            impact.reset();
            CHECK(impact.collided()==stock->count);
        }
        {
            scene.load("E1060");
            auto stock=std::make_unique<engine::World>();
            CHECK(stock->parse(hal::member(disk->read("Etc.pac"),"M1060.PUZ")));
            std::vector<engine::Instance> list;
            for(unsigned i=0;i<stock->count;++i) list.emplace_back(stock->actors[i]);
            engine::Mission gap(*stock,list,&scene);
            for(auto id:gap.inventory()) CHECK(gap.store(id));
            gap.run();
            for(int tick=0;tick<600;++tick) gap.tick();
            CHECK(gap.fallen()<stock->count && !gap.open());
            CHECK(gap.state()==engine::Phase::Blocked);
        }
        for(auto [environment,medium]:{std::pair{"E2060",Motion::Magma},std::pair{"E3010",Motion::Water}}){
            scene.load(environment);
            auto env=scene.model(environment);
            CHECK(env);
            bool found=false;
            for(auto& batch:env->batches) found|=batch.second.hazard==medium;
            CHECK(found);
            std::string data=std::string("PUZVER 1\n")+environment+";Environment;0;0;0;0;1;0;0;\n"
                "T0011;a;0;0;0;0;0;0;1;S;Solver;x;\nU0179;b;0;-15;0;0;0;0;1;\n";
            auto trial=std::make_unique<engine::World>();
            CHECK(trial->parse({reinterpret_cast<const uint8_t*>(data.data()),uint32_t(data.size())}));
            bool submerged=false;
            for(auto& floor:env->floors){
                if(submerged) break;
                for(int heading=0;heading<4 && !submerged;++heading){
                    std::vector<engine::Instance> actors;
                    for(unsigned i=0;i<trial->count;++i) actors.emplace_back(trial->actors[i]);
                    auto& agent=actors[1];auto& arrow=actors[2];
                    agent.x=arrow.x=floor.x;agent.y=arrow.y=floor.y;agent.z=arrow.z=floor.z;
                    agent.y+=15;arrow.angle=heading*1.5707963f;arrow.az=1;
                    engine::Mission test(*trial,actors,&scene);
                    test.run();
                    for(int tick=0;tick<400;++tick){
                        test.tick();
                        auto visual=test.displayed(1);
                        if(visual.playback.motion!=medium || !visual.visible) continue;
                        float height=visual.z;
                        for(int j=0;j<25;++j) test.tick();
                        CHECK(test.displayed(1).z<height);
                        for(int j=0;j<25;++j) test.tick();
                        CHECK(!test.displayed(1).visible && test.state()==Phase::Blocked);
                        submerged=true;
                        std::printf("immersion %s %.1f %.1f %.1f %d\n",environment,floor.x,floor.y,floor.z,heading);
                        break;
                    }
                }
            }
            CHECK(submerged);
        }
        scene.load("E1020");
        scene.load("OG0019A");
        scene.load("T0011");
        CHECK(scene.model("OG0019A")->openingTicks==258);
        CHECK(scene.model("T0011")->victoryTicks==152);
        for(int i=11;i<=16;++i){
            auto kind="T00"+std::to_string(i);
            scene.load(kind);
            CHECK(scene.model(kind)->fallTicks==32);
            auto actor=*scene.model(kind);
            for(auto clip:{Motion::Impact,Motion::Water,Motion::Magma,Motion::Fall})
                CHECK(actor.voices.count(clip) && hal::member(disk->read("Audio.pac"),actor.voices.at(clip).c_str()));
            using engine::Motion;
            for(auto clip:{Motion::Idle,Motion::Run,Motion::Press,Motion::Fidget,Motion::Victory,
                           Motion::LoseBalance,Motion::Fall,Motion::Jump,Motion::Zap,Motion::Land,Motion::Impact,Motion::Water,
                           Motion::Magma,Motion::ClimbUp,Motion::ClimbDown,Motion::Gadget,Motion::Launch}){
                auto sample=[&](unsigned tick){
                    actor.animate(actor,{clip,tick});
                    std::vector<float> position;
                    for(auto& batch:actor.batches) for(auto& v:batch.second.vertices){
                        position.insert(position.end(),{v.x,v.y,v.z});
                    }
                    return position;
                };
                auto start=sample(0),middle=sample(12);
                CHECK(!start.empty() && start.size()==middle.size());
                float delta=0;
                for(size_t k=0;k<start.size();++k){
                    CHECK(std::isfinite(start[k]) && std::isfinite(middle[k]));
                    delta=std::max(delta,std::abs(start[k]-middle[k]));
                }
                if(delta<.001f) std::fprintf(stderr,"Static clip %s %d\n",kind.c_str(),int(clip));
                CHECK(delta>=.001f);
            }
        }
        auto model=scene.model("E1020");
        CHECK(model && model->floors.size()>=12);
        bool supported=false;
        for(auto& box:model->floors){
            if(box.z==108 && box.contains(-500,-90)) supported=true;
            CHECK(!box.contains(30000,30000));
        }
        CHECK(supported);
        engine::Platform rotated{10,20,36,0,1,-1,0,20,5};
        CHECK(rotated.contains(15,40) && !rotated.contains(16,40));
        CHECK(!rotated.contains(10,41));
        // The stock arrows point straight across an 80-unit hole. Check
        // every tick, since a failed trial alone could hide a later stop.
        engine::Mission plan(*puzzle,list,&scene);
        unsigned runner=0;
        while(runner<puzzle->count && !puzzle->actors[runner].solver) ++runner;
        CHECK(runner<puzzle->count);
        auto supportedAt=[&](float x,float y){
            for(auto& platform:model->floors)
                if(platform.z==108 && platform.contains(x,y)) return true;
            return false;
        };
        CHECK(plan.displayed(runner).playback.motion==engine::Motion::Idle);
        unsigned fallingFrames=0,foliageFrames=0;
        CHECK(!supportedAt(-220,-410));
        CHECK(!plan.canPlace(plan.inventory().front(),-220,-410,108));
        CHECK(!plan.canPlace(plan.inventory().front(),-220,-410,12345));
        plan.run();
        for(int i=0;i<600;++i){
            plan.tick();
            CHECK(supportedAt(list[runner].x,list[runner].y));
            auto visual=plan.displayed(runner);
            if(plan.fallen()==runner && visual.visible){
                if(visual.playback.motion==engine::Motion::Foliage) ++foliageFrames;
                else CHECK(visual.playback.motion==(fallingFrames<24?engine::Motion::LoseBalance:engine::Motion::Fall));
                CHECK(visual.x>=-225 && visual.z<=110);
                ++fallingFrames;
            }
            CHECK(!plan.open() && !puzzle->solved && !plan.consume(Cue::Victory));
        }
        CHECK(plan.state()==Phase::Blocked && plan.consume(Cue::Fail));
        CHECK(foliageFrames==48 && fallingFrames>foliageFrames && !plan.displayed(runner).visible);
        CHECK(list[runner].x>=-180 && list[runner].x<-170 && list[runner].y==-410);
        plan.reset();
        CHECK(plan.displayed(runner).visible && plan.fallen()==list.size());
        for(int turn=1;turn<=4;++turn){
            plan.select(plan.inventory().front());
            plan.run();
            for(int i=0;i<300;++i) plan.tick();
            CHECK(plan.state()==Phase::Blocked && plan.fallen()==runner);
            CHECK(!plan.displayed(runner).visible && !plan.open());
            if(turn==1) CHECK(list[runner].y>-220 && list[runner].y<=-210);
            if(turn==3){
                CHECK(list[runner].y<-440 && list[runner].y>=-450);
            }
            plan.reset();
        }
        engine::Toolbox box(plan,list,scene);
        auto view=engine::camera(0,0,1);
        auto id=plan.inventory().at(0);
        CHECK(plan.store(id));
        hal::Input input{};
        input.slot=1;input.click=true;
        input.x=-500*view[0]-90*view[4];
        input.y=-500*view[1]-90*view[5]+108*view[9];
        box.handle(input,view);
        CHECK(plan.consume(engine::Cue::Place));
        CHECK(!box.invalid && list[id].visible && list[id].x==-500 && list[id].y==-90);
        input={};input.click=true;input.x=-.9f;input.y=-.9f;
        box.handle(input,view);
        CHECK(box.selected==0);
        input={};input.rotate=true;
        box.handle(input,view);
        CHECK(plan.consume(engine::Cue::Rotate));
        input={};input.click=true;input.x=.99f;input.y=.8f;
        box.handle(input,view);
        CHECK(box.invalid && list[id].x==-500);
        plan.run();plan.reset();
        CHECK(list[id].visible && list[id].x==-500 && list[id].y==-90);
        auto solution=std::make_unique<engine::World>();
        CHECK(solution->parse(hal::member(disk->read("Etc.pac"),"M1020_SOLVED.PUZ")));
        plan.apply(*solution);
        plan.run();
        bool detour=false;
        for(int i=0;i<600;++i){
            plan.tick();
            CHECK(supportedAt(list[runner].x,list[runner].y));
            detour|=list[runner].y==-90;
        }
        CHECK(detour && plan.state()==Phase::Complete && plan.open() && plan.consume(Cue::Victory));
    }
    return 0;
}
