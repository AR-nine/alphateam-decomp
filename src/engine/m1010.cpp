#include "engine/m1010.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace engine {
namespace {
constexpr float quarter=1.57079632679f;
unsigned find(const std::vector<Instance>& objects,const char* id,unsigned occurrence=0){
    for(unsigned i=0;i<objects.size();++i)
        if(objects[i].kind==id && occurrence--==0) return i;
    throw std::runtime_error(std::string("Missing M1010 actor ")+id);
}
}
const char* soundName(Cue cue){
    switch(cue){
        case Cue::Click:return "CLICK001.DDS";
        case Cue::Tile:return "U0179_ON.DDS";
        case Cue::Button:return "PLUNGER.DDS";
        case Cue::Door:return "OG0019A_OPENING.DDS";
        case Cue::Agent:return "T0011_YEAH.DDS";
        default:throw std::invalid_argument("Unknown cue");
    }
}
Mission::Mission(World& w,std::vector<Instance>& instances):
    world(w),objects(instances),start(objects.at(find(objects,"T0011"))),
    first(find(objects,"U0179")),second(find(objects,"U0179",1)),
    agent(find(objects,"T0011")),button(find(objects,"OG0019B")),
    panel(find(objects,"OG0004")),door(find(objects,"OG0019A")),closedZ(objects[door].z){
    if(objects.size()!=w.count) throw std::runtime_error("M1010 actor count mismatch");
    if(objects[first].y<objects[second].y) std::swap(first,second);
}
bool Mission::consume(Cue cue){
    unsigned mask=1u<<unsigned(cue);
    bool hit=(events&mask)!=0;
    events&=~mask;
    return hit;
}
bool Mission::points(unsigned index,int direction) const {
    auto& tile=objects[index];
    return (int(std::lround(tile.angle*tile.az/quarter))%4+4)%4==direction;
}
void Mission::select(unsigned i){
    if(phase!=Phase::Planning || !editable(i)) return;
    if(i==panel){
        emit(Cue::Click);
        world.signal("panel");
        return;
    }
    auto& tile=objects[i];
    tile.angle=quarter*((int(std::lround(tile.angle*tile.az/quarter))+5)%4);
    tile.ax=tile.ay=0;
    tile.az=1;
    emit(Cue::Tile);
}
void Mission::reset(){
    phase=Phase::Planning;
    leg=Leg::FirstTile;
    opening=events=elapsed=duration=0;
    objects[agent]=start;
    objects[door].z=closedZ;
    world.solved=false;
    for(unsigned i=0;i<world.count;++i){
        auto& a=world.actors[i];
        a.pending=a.active=false;
        a.age=0;
    }
}
void Mission::moveTo(float x,float y){
    auto& a=objects[agent];
    fromX=a.x;fromY=a.y;toX=x;toY=y;
    float dx=x-fromX,dy=y-fromY;
    duration=std::max(1u,unsigned(std::ceil(std::hypot(dx,dy)/7.5f)));
    elapsed=0;
    a.angle=std::atan2(-dx,-dy);
    a.ax=a.ay=0;
    a.az=1;
}
void Mission::run(){
    if(phase!=Phase::Planning) return;
    reset();
    phase=Phase::Running;
    moveTo(objects[first].x,objects[first].y);
}
void Mission::tick(){
    world.tick();
    if(world.actors[door].active && !open()){
        if(!opening) emit(Cue::Door);
        ++opening;
        objects[door].z=closedZ+opening*6.f;
    }
    if(phase!=Phase::Running) return;
    auto& a=objects[agent];
    auto& target=objects[door];
    if(leg==Leg::WaitForDoor){
        if(open()){
            leg=Leg::Exit;
            moveTo(target.x+32,target.y);
        } else if(++elapsed>120) phase=Phase::Blocked;
        return;
    }
    float progress=float(++elapsed)/duration;
    a.x=fromX+(toX-fromX)*progress;
    a.y=fromY+(toY-fromY)*progress;
    a.z=start.z+2.0f*std::abs(std::sin(elapsed*.36f));
    if(elapsed<duration) return;
    a.z=start.z;
    switch(leg){
        case Leg::FirstTile:
            if(!points(first,0)){phase=Phase::Blocked;return;}
            emit(Cue::Tile);
            leg=Leg::SecondTile;
            moveTo(objects[second].x,objects[second].y);
            break;
        case Leg::SecondTile:
            if(!points(second,1)){phase=Phase::Blocked;return;}
            emit(Cue::Tile);
            leg=Leg::Button;
            moveTo(objects[button].x+45,objects[button].y);
            break;
        case Leg::Button:
            // Let the PUZ Activate/Tagname links propagate on subsequent ticks.
            world.actors[button].pending=true;
            emit(Cue::Button);
            leg=Leg::Approach;
            moveTo(a.x,target.y);
            break;
        case Leg::Approach:

            leg=Leg::WaitForDoor;
            elapsed=0;
            break;
        case Leg::WaitForDoor: break;
        case Leg::Exit:
            phase=Phase::Complete;
            emit(Cue::Agent);
            break;
    }
}
}
