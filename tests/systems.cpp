#include "engine/mission.hpp"
#include "engine/menu.hpp"
#include <cmath>
#include <cstdio>
#include <string>
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"Line %d: %s\n",__LINE__,#x);return 1;} } while(false)
using namespace engine;
static bool parse(World& w,const std::string& s){
    return w.parse({reinterpret_cast<const uint8_t*>(s.data()),uint32_t(s.size())});
}
int main(){
    std::vector<std::string> names={"CREDITS.PUZ","M1010.PUZ","M4060.PUZ","M4060_SOLVED.PUZ"};
    Menu menu(names);
    hal::Input key{};
    key.menu=true;
    CHECK(menu.input(key,1)==Menu::Action::None && menu.open && menu.choice()==1);
    key={};key.slot=4;menu.input(key,1);
    CHECK(menu.matches.size()==2 && menu.choice()==2);
    key={};key.vertical=1;key.activate=true;
    CHECK(menu.input(key,1)==Menu::Action::Choose && menu.choice()==3);
    key={};key.slot=2;key.activate=true;
    CHECK(menu.input(key,1)==Menu::Action::None && menu.matches.empty());
    key={};key.all=true;key.reset=false;menu.input(key,1);
    CHECK(menu.matches.size()==4);
    key={};key.reset=true;
    CHECK(menu.input(key,1)==Menu::Action::Restart);
    key={};key.menu=true;
    CHECK(menu.input(key,1)==Menu::Action::Resume && !menu.open);
    World world{};
    // Different ordering, three elevations, a nested actor, a decoy outside the lane.
    std::string level=
        "PUZVER 1\n"
        "OG0051;gate;200;80;180;0;0;0;1;S;Tagname;exit;S;Goal;x;\n"
        "OG0019B;plunger;200;0;180;0;0;0;1;S;Activate;EXIT;\n"
        "U0179;decoy;20;21;0;0;0;0;1;\n"
        "\t:0\\1:T0015;pilot;0;0;0;1.5708;0;0;-1;S;Solver;x;\n"
        "U0023;jump;100;0;36;0;0;0;1;\n"
        "U0181;belt;50;0;0;1.5708;0;0;-1;\n"
        "Option AmbientSound;room;0.1\n";
    CHECK(parse(world,level) && world.count==6);
    std::vector<Instance> actors;
    for(unsigned i=0;i<world.count;++i) actors.emplace_back(world.actors[i]);
    CHECK(actors[3].kind=="T0015");
    Mission mission(world,actors);
    mission.run();
    bool air=false,press=false;
    for(int i=0;i<160;++i){
        mission.tick();
        air|=actors[3].z>180;
        press|=actors[3].playback.motion==Motion::Press;
    }
    CHECK(air && press && mission.consume(Cue::Jump) && mission.consume(Cue::Belt));
    CHECK(mission.open() && mission.state()==Phase::Complete && !world.actors[2].active);
    mission.reset();
    CHECK(!mission.open() && actors[3].x==0 && actors[3].playback.motion==Motion::Rest);

    std::string circuit=
        "PUZVER 1\n"
        "U0045;power;0;0;0;0;0;0;1;S;Tagname;start;\n"
        "CU0002;wire;0;0;0;0;0;0;1;S;Actor1;power-Out;S;Actor2;sink-In;S;DriveActor;power;\n"
        "OG0016B;sink;0;0;0;0;0;0;1;S;Activate;door;\n"
        "OG0051;exit;0;0;0;0;0;0;1;S;Goal;x;S;Tagname;door;I;Number;2;\n"
        "OG0004;other;0;0;0;0;0;0;1;S;Activate;door;S;Tagname;second;\n";
    CHECK(parse(world,circuit) && world.signal("start"));
    for(int i=0;i<8;++i) world.tick();
    CHECK(world.actors[2].active && world.actors[3].received==1 && !world.solved);
    CHECK(world.signal("start"));
    world.tick();world.tick();
    CHECK(!world.solved && world.signal("second"));
    world.tick();
    CHECK(!world.solved);
    world.tick();
    CHECK(world.solved);

    std::string beam=
        "PUZVER 1\n"
        "U0198;laser;0;100;0;0;0;0;1;S;Tagname;laser;\n"
        "U0200;mirror;0;0;0;0;0;0;1;\n"
        "OG0018B;receiver;-200;0;0;0;0;0;1;S;Activate;gate;\n"
        "OG0019A;exit;0;0;0;0;0;0;1;S;Goal;x;S;Tagname;gate;\n";
    CHECK(parse(world,beam));
    actors.clear();
    for(unsigned i=0;i<world.count;++i) actors.emplace_back(world.actors[i]);
    Mission laser(world,actors);
    CHECK(world.signal("laser"));
    laser.tick();laser.tick();laser.tick();
    CHECK(laser.consume(Cue::Laser) && world.solved);

    Track t;
    t.position={{0,{0,0,0,0}},{10,{20,40,0,0}}};
    t.rotation={{0,{1,0,0,0}},{10,{0,0,0,1}}};
    auto mid=t.sample(5);
    CHECK(mid[12]==10 && mid[13]==20 && std::abs(mid[0])<.0001f && mid[1]>.999f);
    CHECK(t.sample(-1)[12]==0 && t.sample(12)[12]==20);
    Playback run{Motion::Run,30},pressClip{Motion::Press,30};
    CHECK(run.sample(2,6)==3 && pressClip.sample(2,6)==6);
    t.rotation.back().value={-1,0,0,0};
    CHECK(t.sample(5)[0]==1);
}
