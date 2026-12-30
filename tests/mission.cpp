#include "engine/toolbox.hpp"
#include "hal/host.hpp"
#include <cstdio>
#include <sstream>
#include <string>
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"Failed at %d: %s\n",__LINE__,#x);return 1;} } while(false)

int main(int argc,char** argv){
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
        for(unsigned lesson=1;lesson<=4;++lesson){
            auto key="M00"+std::to_string(lesson)+"0.PUZ";
            auto w=std::make_unique<engine::World>();
            CHECK(w->parse(hal::member(archive,key.c_str())) && w->training==lesson);
            std::vector<engine::Instance> list;
            for(unsigned i=0;i<w->count;++i) list.emplace_back(w->actors[i]);
            engine::Mission m(*w,list);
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
            for(int t=0;t<300;++t) m.tick();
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
            using engine::Motion;
            for(auto clip:{Motion::Idle,Motion::Run,Motion::Press,Motion::Fidget,Motion::Victory,
                           Motion::LoseBalance,Motion::Fall,Motion::Jump,Motion::Zap,Motion::Land}){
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
        unsigned fallingFrames=0;
        CHECK(!supportedAt(-220,-410));
        CHECK(!plan.canPlace(plan.inventory().front(),-220,-410,108));
        plan.run();
        for(int i=0;i<600;++i){
            plan.tick();
            CHECK(supportedAt(list[runner].x,list[runner].y));
            auto visual=plan.displayed(runner);
            if(plan.fallen()==runner && visual.visible){
                CHECK(visual.playback.motion==(fallingFrames<24?engine::Motion::LoseBalance:engine::Motion::Fall));
                CHECK(visual.x>=-225 && visual.z<=110);
                ++fallingFrames;
            }
            CHECK(!plan.open() && !puzzle->solved && !plan.consume(Cue::Victory));
        }
        CHECK(plan.state()==Phase::Blocked && plan.consume(Cue::Fail));
        CHECK(fallingFrames==engine::Mission::dropTicks && !plan.displayed(runner).visible);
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
