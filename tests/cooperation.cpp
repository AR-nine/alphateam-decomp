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
    for(bool linked:{false,true}){
        auto rescue=load(
            "OG0048;cage;0;0;0;0;0;0;1;S;Tagname;cell;\n"
            ":7:T0013;prisoner;0;0;68;0;0;0;1;S;Solver;x;\n"
            "OG0019B;plate;0;-120;0;0;0;0;1;S;Activate;gate;\n"
            "T0011;helper;200;200;0;0;0;0;1;\n"
            "OG0002B;release;200;0;0;0;0;0;1;S;Activate;"+std::string(linked?"cell":"other")+";\n");
        rescue.run();
        for(int t=0;t<120;++t){
            rescue.tick();
            if(!world.actors[0].active) CHECK(actors[1].y==0 && actors[1].z==68);
        }
        CHECK(world.actors[4].active && world.actors[0].active==linked);
        CHECK(world.actors[2].active==linked);
        rescue.reset();
        CHECK(!world.actors[0].active && actors[1].z==68);
    }
    auto panels=load(
        "T0011;runner;0;100;0;0;0;0;1;S;Solver;x;\n"
        "OG0019B;a;0;0;0;0;0;0;1;S;Activate;gate;\n"
        "OG0019B;b;200;0;0;0;0;0;1;S;Activate;gate;\n"
        "OG0019A;door;200;-100;0;0;0;0;1;S;Tagname;gate;S;Goal;x;I;Number;2;\n");
    panels.run();
    for(int i=0;i<180;++i) panels.tick();
    CHECK(world.actors[1].active && world.actors[2].active && panels.state()==Phase::Complete);

    // An energized receiver opens only its own lock. The solver must
    // not be routed to a second switch or awarded a partially open door.
    for(int locks:{1,2}){
        auto signal=load(
            "T0015;runner;0;60;0;0;0;0;1;S;Solver;x;\n"
            "U0198;source;0;0;0;0;0;0;1;\n"
            "OG0018B;receiver;0;-300;0;0;0;0;1;S;Activate;lamp;\n"
            "OG0004;lamp;500;0;0;0;0;0;1;S;Tagname;lamp;S;Activate;gate;\n"
            "OG0019A;door;600;0;0;0;0;0;1;S;Tagname;gate;S;Goal;x;I;Number;"+std::to_string(locks)+";\n");
        signal.run();
        for(int tick=0;tick<600;++tick){
            signal.tick();
            CHECK(actors[0].x==0);
            if(signal.state()==Phase::Complete) CHECK(locks==1 && signal.open());
        }
        CHECK(world.actors[4].received==1);
        CHECK((signal.state()==Phase::Complete)==(locks==1));
        CHECK(signal.consume(Cue::Victory)==(locks==1));
    }
    auto beam=load(
        "T0015;runner;0;60;0;0;0;0;1;S;Solver;x;\n"
        "U0198;source;0;0;0;0;0;0;1;\n"
        "U0038;fuse;45;-100;0;1.5708;0;0;-1;\n"
        "OG0018B;sensor;0;-240;0;0;0;0;1;\n"
        "U0038;behind;0;-360;0;0;0;0;1;\n");
    beam.run();
    for(int i=0;i<14;++i) beam.tick();
    CHECK(world.actors[2].active && world.actors[3].active && !world.actors[4].active);

    auto payload=load(
        "T0011;runner;0;60;0;0;0;0;1;S;Solver;x;\n"
        "U0206;rocker;0;0;0;0;0;0;1;S;Cpnd;;\n"
        ":0:U0196;weight;60;0;10;1.5708;0;0;-1;I;Locked;1;\n"
        "OG0019B;switch;360;0;0;0;0;0;1;S;Activate;gate;\n"
        "OG0019A;gate;360;-120;0;0;0;0;1;S;Tagname;gate;S;Goal;x;\n");
    payload.run();
    for(int i=0;i<15;++i) payload.tick();
    CHECK(world.actors[1].active && !world.actors[3].active);
    payload.reset();
    for(int i=0;i<40;++i) payload.tick();
    CHECK(!world.actors[3].active);
    payload.run();
    for(int i=0;i<180;++i) payload.tick();
    CHECK(world.actors[3].active && payload.state()==Phase::Complete);
    auto pad=load(
        "T0011;pusher;0;100;0;0;0;0;1;F;Momentum;10;\n"
        "U0057;pad;0;0;0;0;0;0;1;S;Cpnd;;\n"
        ":0:T0013;rider;0;0;0;0;0;0;1;S;Solver;x;\n"
        "OG0057;wall;0;-60;0;0;0;0;1;\n"
        "OG0019B;button;0;-120;0;0;0;0;1;S;Activate;door;\n"
        "OG0019A;exit;0;-180;0;0;0;0;1;S;Goal;x;S;Tagname;door;\n");
    pad.run();
    unsigned frames=0;
    for(int i=0;i<160;++i){
        pad.tick();
        for(auto& b:pad.explosions()){
            CHECK(!actors[b.source].visible);
            CHECK(b.source==(b.primary?1u:3u));
            CHECK(b.y==-60);
            frames|=1u<<b.frame(world.ticks,12);
        }
    }
    CHECK(frames==4095 && pad.explosions().empty());
    CHECK(pad.state()==Phase::Complete && !actors[3].visible);
    auto objective=load(
        "T0011;a;0;0;0;0;0;0;1;S;Solver;x;\n"
        "OG0019B;press;0;-100;0;0;0;0;1;S;Activate;end;\n"
        "OG9998;event;0;5000;0;0;0;0;1;I;Invisible;1;S;Tagname;end;S;Goal;x;\n");
    objective.run();
    for(int i=0;i<24;++i) objective.tick();
    CHECK(objective.state()==Phase::Complete && objective.consume(Cue::Victory));
    auto turn=load(
        "T0011;a;0;0;0;0;0;0;1;S;Solver;x;\n"
        "U0179;arrow;0;-60;0;1.5708;0;0;1;\n"
        "U0175;drive;-60;-60;0;0;0;0;1;\n"
        "OG0019B;press;0;-160;0;0;0;0;1;S;Activate;end;\n"
        "OG0019A;door;0;-240;0;0;0;0;1;S;Tagname;end;S;Goal;x;\n");
    turn.run();
    for(int i=0;i<180;++i) turn.tick();
    CHECK(turn.state()==Phase::Complete && world.actors[2].active);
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
    auto drive=load(
        "U0045;switch;0;0;0;0;0;0;1;S;Tagname;start;\n"
        "U0071;motor;100;0;0;0;0;0;1;\n"
        "U0078;winch;200;0;0;0;0;0;1;\n"
        "U0074;pulley;300;0;0;0;0;0;1;\n"
        "U0067;load;400;0;0;0;0;0;1;\n"
        "OG0015B;terminal;500;0;0;0;0;0;1;S;Activate;gate;\n"
        "OG0051;exit;600;0;0;0;0;0;1;S;Goal;x;S;Tagname;gate;\n"
        "CU0001;b;0;0;0;0;0;0;1;S;Actor1;load-BeltNode;S;Actor2;terminal-BeltNode;S;DriveActor;load;\n"
        "CU0003;r;0;0;0;0;0;0;1;S;Act;winch-RopeConn1,pulley-RopeConn1,load-RopeConn2;\n"
        "CU0001;a;0;0;0;0;0;0;1;S;Actor1;winch-BeltNode;S;Actor2;motor-BeltNode;S;DriveActor;motor;\n"
        "CU0002;e;0;0;0;0;0;0;1;S;Actor1;switch-Out;S;Actor2;motor-In;S;DriveActor;switch;\n");
    CHECK(world.linkCount==4 && world.links[1].size==3);
    CHECK(drive.store(3) && world.signal("start"));
    for(int i=0;i<30;++i) drive.tick();
    CHECK(world.actors[2].active && !world.actors[4].active && !world.solved);
    CHECK(drive.place(3,300,0,0) && drive.reverse(3));
    CHECK(world.signal("start"));
    for(int i=0;i<5;++i) drive.tick();
    CHECK(world.actors[3].active && !world.actors[4].active);
    for(int i=0;i<10;++i) drive.tick();
    CHECK(world.solved && world.links[0].speed==-1);
    drive.reset();
    CHECK(!world.solved && world.links[1].progress==0);
    auto manual=load(
        "U0078;winch;0;0;0;0;0;0;1;S;RopeSource;hook;S;Tagname;start;\n"
        "U0074;roller;200;0;0;0;0;0;1;S;RopeThrough;;\n"
        "OG0053;pull;300;0;0;0;0;0;1;S;RopeSink;port;S;Activate;gate;\n"
        "OG0051;door;600;0;0;0;0;0;1;S;Tagname;gate;S;Goal;x;\n");
    CHECK(!manual.connect({0,1,0}) && !manual.connect({0,3}));
    CHECK(manual.connect({0,1,2}) && world.linkCount==1);
    CHECK(world.signal("start"));
    for(int i=0;i<8;++i) manual.tick();
    CHECK(world.solved);
    CHECK(manual.connect({0,1,2}) && world.linkCount==0);
    CHECK(!world.solved);
    auto nested=load(
        "U0004;board;10;20;36;0;0;0;1;\n"
        "\t:0:T0011;passenger;60;20;72;0;0;0;1;S;Solver;x;\n");
    CHECK(nested.place(0,100,100,72));
    nested.select(0);
    CHECK(actors[1].x==100 && actors[1].y==50 && actors[1].z==108);
    CHECK(nested.store(0) && !actors[1].visible);
}
