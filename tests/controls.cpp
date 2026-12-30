#include "engine/hud.hpp"
#include "engine/orbit.hpp"
#include "engine/gamepad.hpp"
#include <cstdio>
using namespace engine;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#c);return 1;}}while(false)
int main(){
    CHECK(hal::xbuttons(0x1001)==((1u<<hal::South)|(1u<<hal::Up)));
    CHECK(hal::xbuttons(0xf3ff)==(1u<<hal::ButtonCount)-1);
    CHECK(hal::signedRange(3,3,127)==-32768 && hal::signedRange(127,3,127)==32767);
    CHECK(hal::signedRange(0,0,0)==0 && !hal::pov(65535));
    CHECK(hal::pov(4500)==((1u<<hal::Up)|(1u<<hal::Right)));
    hal::PadBridge bridge;
    hal::Pad native{};
    native.down=1;native.lx=.75f;
    std::vector<hal::DeviceState> routes{{"XInput #0",native},{"SDL Controller #0",native}};
    CHECK(bridge.merge(routes,1).pressed==1);
    routes.pop_back();
    auto held=bridge.merge(routes,1);
    CHECK(!held.pressed && held.lx==.75f && held.down==1);
    CHECK(!bridge.merge({},0).down && bridge.merge(routes,0).pressed==1);
    hal::Pad wheel;wheel.lx=-1;
    hal::PadBridge mixed;
    CHECK(mixed.merge({{"WinMM",wheel},{"SDL",{}}},0).lx==0);
    CHECK(mixed.merge({{"WinMM",wheel},{"SDL",native}},0).lx==.75f);
    CHECK(mixed.merge({{"WinMM",wheel},{"SDL",{}}},0).lx==0);
    CHECK(mixed.merge({{"WinMM",wheel},{"SDL",{}}},0).lx==0);
    wheel.lx=.4f;
    CHECK(mixed.merge({{"WinMM",wheel},{"SDL",{}}},0).lx==.4f);
    hal::Options options;
    hal::Input sample{};
    sample.pad.rx=-.8f;
    CHECK(Settings::source(sample)==554);
    Settings::bind(options,15,554);
    Remap remap;
    remap.prepare(sample,options);remap.finish(sample,options);
    CHECK(sample.activate && !sample.pad.rx);
    sample.activate=false;sample.pad.rx=-.8f;
    remap.prepare(sample,options);remap.finish(sample,options);
    CHECK(!sample.activate);
    sample={};sample.pad.pressed=1<<hal::West;
    Settings::bind(options,16,Settings::source(sample));
    remap.prepare(sample,options);remap.finish(sample,options);
    CHECK(sample.reset && !sample.pad.pressed);
    sample={};sample.scan=21;sample.reset=true;
    Settings::bind(options,14,Settings::source(sample));
    remap.prepare(sample,options);remap.finish(sample,options);
    CHECK(sample.reverse && !sample.reset);
    Settings::bind(options,13,21);
    CHECK(!options.bindings[14] && options.bindings[13]==21);

    CHECK(hal::axis(6500,6500)==0 && hal::axis(-5000,6500)==0);
    CHECK(hal::axis(-32768,6500)==-1 && hal::axis(32767,6500)==1);
    CHECK(hal::axis(18000,6500)>.4f && hal::axis(18000,6500)<.5f);
    std::array<int,3> axes{};
    hal::RawMap::parse("2,-1,4",axes);
    CHECK(axes[0]==2 && axes[1]==-1 && axes[2]==4);
    Gamepad pad;
    hal::Input input{};
    input.usingPad=true;
    input.pad.down=1<<hal::Right;
    for(int i=0;i<200;++i) pad.update(input,false,false,false,false);
    CHECK(input.x==.97f);
    input={};input.usingPad=true;
    input.pad.pressed=1<<hal::RB;
    pad.update(input,true,false,false,false);
    CHECK(input.horizontal==1 && !input.cycle);
    input={};input.usingPad=true;
    input.pad.pressed=1<<hal::North;
    pad.update(input,false,true,false,false);
    CHECK(input.reverse && !input.link);
    // Horizontal FOV 60, +Y forward, Z up. Near/far must map to -1/+1.
    auto lens=perspective({0,0,0},{0,1,0},60,20,10000);
    CHECK(std::abs((lens[6]*20+lens[14])/20+1)<1e-5f);
    CHECK(std::abs((lens[6]*10000+lens[14])/10000-1)<1e-5f);
    CHECK(!project(lens,0,-50,0).valid && !project(lens,0,10,0).valid);
    auto nearPoint=project(lens,15,80,0),farPoint=project(lens,15,160,0);
    CHECK(nearPoint.valid && farPoint.valid && std::abs(nearPoint.x-2*farPoint.x)<1e-5f);
    auto popup=Hud::context(nearPoint);
    CHECK(popup.has(576*(1+nearPoint.x),300) && !Hud::context({}).w);
    CHECK(Hud::context({.99f,.92f,true}).x+260<=1152);
    auto tilted=perspective({80,60,220},{-.4f,-.2f,-.9f},60,10,5000);
    auto screen=project(tilted,20,10,36);
    auto ground=unproject(tilted,screen.x,screen.y,36);
    CHECK(screen.valid && ground.valid && std::hypot(ground.x-20,ground.y-10)<.001f);
    std::string raw="NEARFAR 20 10000\r\nCamera;;1;2;3;0;0;0;1;60;S;Intelligent;fixed_pan;\r\n"
        "Camera;;4;5;6;0;0;0;1;45;S;DOOR_CAM;x;\nCamera;;7;8;9;0;0;0;1;60;S;TEEVEE_CAM;x;\n"
        "Camera;;1;2;3;0;0;0;1;60;S;Intelligent;ABORT_CAM;\nCamera;;bad;\n";
    Cameras parsed({reinterpret_cast<const uint8_t*>(raw.data()),uint32_t(raw.size())});
    CHECK(parsed.shots.size()==4 && parsed.nearZ==20 && parsed.shots[0].tag=="fixed_pan");
    CHECK(parsed.shots[1].tag=="DOOR_CAM" && parsed.shots[1].fov==45 && parsed.shots[1].eye.y==5);
    CHECK(parsed.shots[2].tag=="TEEVEE_CAM" && parsed.shots[3].tag=="ABORT_CAM");
    std::string tags="Camera;;1;2;3;0;0;0;1;60;S;Intelligent;ABORT;\nCamera;;1;2;3;0;0;0;1;60;S;Intelligent;x;\n";
    Cameras aliases({reinterpret_cast<const uint8_t*>(tags.data()),uint32_t(tags.size())});
    CHECK(aliases.shots[0].tag=="ABORT_CAM" && aliases.shots[1].tag=="Intelligent");
    auto opposite=parsed.shots.front();
    opposite.forward=opposite.forward*(-1);
    auto mid=flight(parsed.shots.front(),opposite,.5f);
    CHECK(std::abs(mid.forward.length()-1)<.0001f && std::abs(mid.forward.dot(opposite.forward))<.001f);
    World w{};
    std::string data="PUZVER 1\nT0011;a;-500;0;0;0;0;0;1;S;Solver;x;\nT0012;b;500;0;0;0;0;0;1;\n";
    CHECK(w.parse({reinterpret_cast<const uint8_t*>(data.data()),uint32_t(data.size())}));
    std::vector<Instance> items{Instance(w.actors[0]),Instance(w.actors[1])};
    Orbit cam(w,items);
    cam.shell.push_back({{5,-10,-10},{0,30,0},{0,0,30}});
    CHECK(!cam.clearPath({0,0,0},{40,0,0}) && cam.clearPath({0,0,0},{4,0,0}));
    CHECK(cam.sweep({-60,0,0},{50,0,0}).x<5-cam.cameras.nearZ);
    CHECK(cam.sweep({-60,-13,0},{50,-13,0}).x<5); // Edge grazed by near plane only.
    CHECK(cam.sweep({0,0,0},{-50,0,0}).x==-50);
    cam.setView({-60,0,0},{1,0,0},60);
    for(int i=0;i<80;++i) cam.slide({2,0,0});
    CHECK(cam.eye().x<=5-cam.clearance()+.01f);
    cam.slide({-20,0,0});
    CHECK(cam.eye().x<5-cam.clearance()-19);
    cam.fixed=false;
    cam.constrainedView=true;cam.constrained={-45,0,0};
    hal::Input pivot{};pivot.lookX=.02f;
    cam.step(pivot,items,false);
    CHECK(std::abs(cam.eye().x+45)<.01f);
    cam=Orbit(w,items);
    {
        Orbit manual(w,items);
        manual.cameras.shots={{{100,10,240},{0,1,0},60,"",""},
                              {{200,15,275},{1,0,0},48,"",""}};
        manual.presets={0,1};
        hal::Input next{};next.preset=-1;
        manual.step(next,items,false);
        CHECK(manual.eye().x==200 && manual.fov==48);
        next.preset=1;manual.step(next,items,false);
        CHECK(manual.eye().x==100 && manual.fov==60);
        CameraDrag drag;
        hal::Input down{};down.click=true;down.leftHeld=true;
        for(int id:{1,2}){
            auto press=down;
            drag.update(press,id);
            CHECK(press.preset==(id==1?-1:1) && drag.pressed==id);
            hal::Input hold{};hold.leftHeld=true;
            for(int tick=0;tick<15;++tick) drag.update(hold,id);
            CHECK(!hold.preset && drag.pressed==id);
            hold.leftHeld=false;
            drag.update(hold,id);
            CHECK(drag.pressed==-1);
        }
        drag.update(down,5);
        manual.step(down,items,false);
        auto before=manual.eye();
        hal::Input move{};move.leftHeld=true;move.dragY=.1f;move.dragX=.15f;
        drag.update(move,-1);
        manual.step(move,items,false);
        CHECK(std::abs(manual.eye().y-before.y-53)<.001f && manual.eye().x==before.x);
        hal::Input up{};drag.update(up,-1);
        CHECK(drag.button==-1);
        before=manual.eye();
        auto dir=manual.forward();
        drag.update(down,6);
        move.dolly=0;
        drag.update(move,5);
        manual.step(move,items,false);
        CHECK((manual.eye()-before).length()<.001f);
        CHECK(manual.forward().x>dir.x && manual.forward().z>dir.z);
        drag.update(up,-1);
        dir=manual.forward();
        manual.step(up,items,false);
        CHECK((manual.forward()-dir).length()<.001f);
    }
    CHECK(cam.agents.size()==2);
    hal::Input key{};
    key.zoom=1;key.x=.25f;key.y=.15f;
    auto anchor=unproject(cam.view(),key.x,key.y,cam.focus.z);
    cam.step(key,items,false);
    CHECK(std::abs(unproject(cam.view(),key.x,key.y,cam.focus.z).x-anchor.x)<.01f);
    key={};key.dx=1;key.tilt=500;key.zoom=100;
    for(int i=0;i<150;++i) cam.step(key,items,false);
    CHECK(cam.pitch<=1.421f && cam.zoom<=4 && cam.focus.x<=500);
    float speed=cam.vx;
    cam.step({},items,false);
    CHECK(cam.vx>0 && cam.vx<speed);
    key={};key.home=true;
    cam.step(key,items,false);
    for(int i=0;i<120;++i) cam.step({},items,false);
    CHECK(std::abs(cam.focus.x)<.001f && cam.zoom<1.1f);
    cam.step({},items,true);
    key={};key.cycle=1;cam.step(key,items,true);
    CHECK(cam.tracking && cam.agent==1);
    cam.step(key,items,true);
    CHECK(cam.agent==0);
    Orbit roomCam(w,items,{{0,0,108,1,0,0,1,600,400}});
    CHECK(roomCam.left==-600 && roomCam.right==600);
    key={};key.held=1;
    for(int n=0;n<210;++n){
        float before=roomCam.yaw;
        roomCam.step(key,items,false);
        float delta=std::remainder(roomCam.yaw-before,6.2831853f);
        CHECK(delta>0 && delta<.036f);
    }
    key={};key.usingPad=true;key.pad.rx=-1;key.pad.ry=1;
    Gamepad{}.update(key,false,false,false,false);
    CHECK(key.orbit<0 && key.tilt>0);
    key={};key.panX=.03f;key.panY=.02f;
    for(int n=0;n<250;++n){
        roomCam.step(key,items,false);
        CHECK(std::abs(roomCam.focus.x)<=600 && std::abs(roomCam.focus.y)<=400);
    }
    Rect region{20,40,30,50};
    CHECK(region.has(20,40) && !region.has(50,40) && !region.has(20,90));

    std::string board="PUZVER 1\nU0179;arrow;0;0;0;0;0;0;1;\n";
    CHECK(w.parse({reinterpret_cast<const uint8_t*>(board.data()),uint32_t(board.size())}));
    std::vector<Instance> objects{Instance(w.actors[0])};
    struct Empty:hal::IFileSystem {hal::Bytes read(const char*) override{return {};}} disk;
    Scene scene({disk},nullptr);
    Mission plan(w,objects);
    Toolbox box(plan,objects,scene);
    Gamepad cursor;
    input={};input.usingPad=true;input.pad.lx=.3f;input.pad.pressed=1<<hal::South;
    cursor.update(input,false,false,false,false);
    auto view=camera(0,0,1);
    box.preview(input,view);
    CHECK(box.hint==3 && box.cell.x==0);
    box.handle(input,view);
    CHECK(box.selected==0);
    box.preview(input,view);
    CHECK(box.hint==1 && box.cell.x==0 && box.cell.y==0);
    box.contextAction(1);
    CHECK(plan.consume(Cue::Rotate));
    box.contextAction(4);
    CHECK(!objects[0].visible);
    std::vector<std::string> levels{"M0010.PUZ","M0010_SOLVED.PUZ","M1010.PUZ","M4010.PUZ"};
    for(int i=0;i<15;++i) levels.push_back("OTHER"+std::to_string(i));
    Menu menu(levels);
    menu.open=true;
    key={};key.click=true;key.y=1-175.f/360;
    for(int tab:{5,1,4,0}){
        key.x=(290+110*tab)/576.f-1;
        menu.input(key,0);
        CHECK(menu.episode==tab && menu.matches.size()==(tab?1:levels.size()));
    }
    key={};key.zoom=-1;menu.input(key,0);
    CHECK(menu.first()==1);
    key.zoom=-100;menu.input(key,0);
    CHECK(menu.first()==11 && menu.cursor==18);
    key={};key.click=true;key.x=915.f/576-1;key.y=1-210.f/360;
    CHECK(menu.input(key,0)==Menu::Action::None && menu.first()==0);
}
