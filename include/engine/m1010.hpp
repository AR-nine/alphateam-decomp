#pragma once
#include "engine/scene.hpp"
namespace engine {
enum class Phase { Planning, Running, Blocked, Complete };
enum class Cue { Click, Tile, Button, Door, Agent, Count };
const char* soundName(Cue cue);

class Mission {
    World& world;
    std::vector<Instance>& objects;
    Instance start;
    unsigned first,second,agent,button,panel,door;
    enum class Leg { FirstTile, SecondTile, Button, Approach, WaitForDoor, Exit };
    Leg leg=Leg::FirstTile;
    unsigned elapsed=0,duration=0,opening=0;
    float fromX=0,fromY=0,toX=0,toY=0,closedZ;
    unsigned events=0;
    Phase phase=Phase::Planning;
    void moveTo(float x,float y);
    void emit(Cue cue){events|=1u<<unsigned(cue);}
    bool points(unsigned index,int direction) const;
public:
    Mission(World&,std::vector<Instance>&);
    Phase state() const {return phase;}
    unsigned secondTile() const {return second;}
    unsigned panelIndex() const {return panel;}
    unsigned agentIndex() const {return agent;}
    unsigned doorIndex() const {return door;}
    bool open() const {return opening==30;}
    bool editable(unsigned i) const {return i==first || i==second || i==panel;}
    bool consume(Cue cue);
    void select(unsigned i);
    void reset();
    void run();
    void tick();
};
}
