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
    World w{};
    std::string data="PUZVER 1\nT0011;a;-500;0;0;0;0;0;1;S;Solver;x;\nT0012;b;500;0;0;0;0;0;1;\n";
    CHECK(w.parse({reinterpret_cast<const uint8_t*>(data.data()),uint32_t(data.size())}));
    std::vector<Instance> items{Instance(w.actors[0]),Instance(w.actors[1])};
    Orbit cam(w,items);
    CHECK(cam.agents.size()==2);
    hal::Input key{};
    key.zoom=1;key.x=.25f;key.y=.15f;
    float anchor=(key.x-cam.x)/cam.zoom;
    cam.step(key,items,false);
    CHECK(std::abs((key.x-cam.x)/cam.zoom-anchor)<.0001f);
    key={};key.dx=1;key.tilt=500;key.zoom=100;
    for(int i=0;i<150;++i) cam.step(key,items,false);
    CHECK(cam.pitch<=1.421f && cam.zoom<=4 && cam.x<2.5f);
    float speed=cam.vx;
    cam.step({},items,false);
    CHECK(cam.vx>0 && cam.vx<speed);
    key={};key.home=true;
    cam.step(key,items,false);
    for(int i=0;i<120;++i) cam.step({},items,false);
    CHECK(std::abs(cam.x)<.001f && cam.zoom<1.1f);
    cam.step({},items,true);
    key={};key.cycle=1;cam.step(key,items,true);
    CHECK(cam.tracking && cam.agent==1);
    cam.step(key,items,true);
    CHECK(cam.agent==0);
    for(int i=0;i<5;++i){
        CHECK(Hud::hit((220+160*i)/576.f-1,.94f)==i);
        CHECK(Hud::hit((323+160*i)/576.f-1,.94f)==-1);
    }
    CHECK(Hud::hit(0,0)==-1);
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
