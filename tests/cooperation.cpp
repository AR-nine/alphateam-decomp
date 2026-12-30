#include "engine/mission.hpp"
#include <cstdio>
#include <stdexcept>
using namespace engine;
#define CHECK(x) do{ if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;} }while(false)
int main(){
    World world{};
    std::vector<Instance> actors;
    std::string source;
    auto load=[&](std::string rows){
        source="PUZVER 1\n"+rows;
        if(!world.parse({reinterpret_cast<const uint8_t*>(source.data()),uint32_t(source.size())}))
            throw std::runtime_error("bad fixture");
        actors.clear();
        for(unsigned i=0;i<world.count;++i) actors.emplace_back(world.actors[i]);
        return Mission(world,actors);
    };
    auto both=load(
        "T0011;runner;0;0;0;0;0;0;1;S;Solver;x;\n"
        "T0012;power;160;0;0;0;0;0;1;F;Momentum;1;\n"
        "OG0019B;pad;0;-75;0;0;0;0;1;S;Activate;door;\n"
        "OG0016B;switch;160;-300;0;0;0;0;1;S;Activate;door;\n"
        "OG0019A;exit;100;-160;0;0;0;0;1;S;Tagname;door;S;Goal;x;I;Number;2;\n");
    both.run();
    for(int i=0;i<30;++i) both.tick();
    CHECK(world.actors[4].received==1 && !both.open() && both.state()==Phase::Running);
    for(int i=0;i<100;++i) both.tick();
    CHECK(world.actors[4].received==2 && both.open() && both.state()==Phase::Complete);
    CHECK(both.consume(Cue::Victory));
    auto collision=load(
        "T0011;a;0;0;0;0;0;0;1;S;Solver;x;\n"
        "T0013;b;0;-200;0;3.14159;0;0;1;F;Momentum;1;\n"
        "U0179;center;0;-100;0;0;0;0;1;\n");
    collision.run();
    for(int i=0;i<150;++i){
        collision.tick();
        CHECK(actors[0].y-actors[1].y>=26);
    }
    CHECK(collision.state()==Phase::Blocked && collision.consume(Cue::Fail));
    std::string path=
        ";a;0;0;0;0;0;0;1;S;Solver;x;\n"
        "OG0038;rock;0;-70;0;0;0;0;1;\n"
        "OG0019B;pad;0;-200;0;0;0;0;1;S;Activate;gate;\n"
        "OG0019A;gate;100;-190;0;0;0;0;1;S;Tagname;gate;S;Goal;x;\n";
    for(auto id:{"T0013","T0011"}){
        auto wall=load(id+path);
        wall.run();
        for(int i=0;i<210;++i) wall.tick();
        bool strong=actors[0].kind=="T0013";
        CHECK(actors[1].visible!=strong && wall.open()==strong);
        wall.reset();CHECK(actors[1].visible);
    }
    auto warp=load(
        "T0011;a;0;0;0;0;0;0;1;S;Solver;x;\n"
        "OG0033;in;0;-100;0;0;0;0;1;S;Activate;out;\n"
        "OG0033;out;500;0;0;0;0;0;1;S;Tagname;out;\n"
        "U0179;tile;500;-100;0;0;0;0;1;\n");
    warp.run();
    for(int i=0;i<30;++i) warp.tick();
    CHECK(actors[0].x==500 && world.actors[3].active);
    auto mirrors=load(
        "U0198;laser;0;100;0;0;0;0;1;S;Tagname;start;\n"
        "U0132;up;0;0;0;0;0;0;1;S;Orientation;pos;\n"
        "U0132;out;0;20;288;3.14159;0;0;1;S;Orientation;neg;\n"
        "OG0018B;sink;0;-100;288;0;0;0;1;S;Activate;door;\n"
        "OG0051;exit;0;-200;288;0;0;0;1;S;Tagname;door;S;Goal;x;\n");
    CHECK(world.signal("start"));
    mirrors.tick();mirrors.tick();mirrors.tick();
    CHECK(world.solved && world.actors[3].active);
    auto trap=load(
        "T0011;a;0;0;0;0;0;0;1;S;Solver;x;\n"
        "OG0020;trap;100;-80;0;1.5708;0;0;1;\n"
        "U0179;tile;0;-200;0;0;0;0;1;\n");
    trap.run();
    for(int i=0;i<20;++i) trap.tick();
    CHECK(trap.state()==Phase::Blocked && !world.actors[2].active);
}
