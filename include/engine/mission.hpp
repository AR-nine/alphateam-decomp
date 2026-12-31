#pragma once
#include "engine/scene.hpp"
namespace engine {
enum class Phase { Planning, Running, Blocked, Complete };
enum class Cue { Click, Tile, Button, Door, Step, Jump, Laser, Belt, Place, Rotate, Victory, Fail, Explode, Warp, Invalid, Count };
const char* soundName(Cue);
class Mission {
    struct Walker {
        unsigned id,node,target,steps=0,wait=0,travel=0;
        int heading;
        std::vector<std::pair<unsigned,int>> turns;
        bool stopped=false,jump=false,waiting=false,threshold=false,corner=false;
        float viaX=0,viaY=0;
        bool wall=false;
        struct Leg {float x,y,z; unsigned ticks; Motion motion;};
        std::vector<Leg> route;
        float ladder=-1,ramp=-1;
        std::vector<std::array<float,3>> drops; // start, end, landing height
        unsigned landing=0;
        Motion launch=Motion::Jump;
        unsigned liftWait=0,stalled=0,obstructed=0,carrier=512;
        float x=0,y=0,z=0,distance=0,supported=1;
        unsigned duration=0;
        Walker(unsigned i,int dir):id(i),node(i),target(i),heading(dir){}
    };
    World& world;
    std::vector<Instance>& objects;
    std::vector<Instance> layout;
    const Scene* scene;
    struct Solid {float lo[3],hi[3];};
    std::map<std::string,std::vector<Solid>> solids;
    bool obstructed(unsigned,const Instance&) const;
    std::vector<Platform> floors;
    struct Surface {float x[3],y[3],z;unsigned owner;};
    std::vector<float> layers;
    std::vector<Surface> surfaces;
    using Wall=std::array<std::array<float,3>,3>;
    std::vector<Wall> walls;
    float wallDistance(const Instance&,const Instance&,float) const;
    void collectSurfaces();
    float supportedWalk(const Instance&,const Instance&) const;
    std::vector<unsigned> tools;
    std::vector<Walker> walkers;
    std::vector<unsigned> prisoners;
    std::vector<std::array<unsigned,4>> edges;
    struct Fall {
        unsigned id,start;
        float dx,dy;
        Motion medium=Motion::Rest;
        float surface=0;
        unsigned contact=0;
    };
    std::vector<std::pair<Surface,Motion>> hazards;
    void beginFall(unsigned,float,float);
    struct Collision {unsigned id,start;float dx,dy;};
    std::vector<Collision> collisions;
    void collide(Walker&);
    bool bypass(const Walker&,float&,float&,float) const;
    float reach(const Instance&,float,float) const;
    std::array<float,4> path(const Walker&,float) const;
    std::vector<Fall> falls;
    std::vector<std::pair<unsigned,unsigned>> shocks;
    unsigned events=0;
    Phase phase=Phase::Planning;
    void emit(Cue cue){events|=1u<<unsigned(cue);}
    void build();
    void advance(Walker&);
    void simulate();
    void mechanisms();
    void explode(unsigned);
    struct Rolling {
        unsigned id,hit,elapsed,duration;
        float x,y,z;
        bool launched;
    };
    std::vector<Rolling> bombs;
    std::array<bool,512> remote{};
    std::array<unsigned,512> operatorId{};
    void roll(unsigned,bool);
    bool remoteExit(unsigned) const;
    std::vector<std::array<float,5>> beams;
    bool ladderRoute(Walker&,const Instance&,const Instance&,bool);
    void aim(Walker&,unsigned);
    struct Impact {unsigned target,remaining;};
    std::vector<Impact> impacts;
    struct Burst {
        float x,y,z;
        unsigned tick,duration,source;
        bool primary;
        unsigned frame(unsigned now,unsigned count) const {return (now-tick)*count/duration;}
    };
    std::vector<Burst> bursts;
    void launch(unsigned);
    void laser(unsigned);
public:
    Mission(World&,std::vector<Instance>&,const Scene* geometry=nullptr);
    const auto& explosions() const {return bursts;}
    const auto& rays() const {return beams;}
    Phase state() const {return phase;}
    unsigned panelIndex() const;
    unsigned doorIndex() const;
    static constexpr unsigned dropTicks=56;
    unsigned collided() const {return collisions.empty()?world.count:collisions.back().id;}
    unsigned failureDelay() const;
    unsigned shocked() const {return shocks.empty()?world.count:shocks.back().first;}
    std::array<float,2> fallDirection() const {
        if(falls.empty()) return {};
        return {falls.back().dx,falls.back().dy};
    }
    unsigned fallen() const {return falls.empty()?world.count:falls.back().id;}
    // Keep the collision body at the last supported point. Only the visual
    // transform descends, so it cannot trip switches on a lower floor.
    Instance displayed(unsigned id) const;
    bool open() const;
    bool sideControl(unsigned) const;
    bool editable(unsigned) const;
    const std::vector<unsigned>& inventory() const {return tools;}
    bool available(unsigned i) const;
    bool reverse(unsigned);
    const World& data() const {return world;}
    bool connect(const std::vector<unsigned>& path);
    bool negative(unsigned i) const {return i<world.count && world.actors[i].negative;}
    bool store(unsigned i);
    const auto& placementLayers() const {return layers;}
    bool hasFloor(float x,float y,float z,unsigned ignore=512) const;
    bool canPlace(unsigned,float,float,float) const;
    bool place(unsigned i,float x,float y,float z);
    bool consume(Cue);
    bool select(unsigned,unsigned quarters=1);
    void apply(const World&);
    void reset();
    bool lessonReady() const;
    void run();
    void tick();
};
}
