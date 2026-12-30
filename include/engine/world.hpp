#pragma once
#include "hal/hal.hpp"
namespace engine {
using hal::Bytes;
struct Actor {
    Bytes kind,name,tag,target,ends[2],driver,route;
    unsigned parent;
    enum Port : unsigned { Power=1, Belt=2, Rope=4 };
    unsigned outputs,inputs;
    bool pulley;
    unsigned required,received;
    bool solver,on,mobile,stored,negative;
    int x,y,z;
    Bytes transform[7];
    bool invisible;
    bool locked,pending,active,goal;
    uint32_t age;
};
struct World {
    struct Link {
        unsigned path[12],size,progress,delay;
        int speed;
        bool rope,belt,initial;
    };
    Link links[128];
    unsigned linkCount;
    Actor actors[512];
    void wire(const World&);
    uint32_t count,ticks,training;
    Bytes source{};
    bool solved;
    bool parse(Bytes puz);
    bool signal(const char* tag);
    void tick();
};
struct Resources {
    hal::IFileSystem& fs;
    Bytes get(const char* archive,const char* name) {
        return hal::member(fs.read(archive),name);
    }
};
}
