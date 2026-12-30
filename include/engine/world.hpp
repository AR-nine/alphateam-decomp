#pragma once
#include "hal/hal.hpp"
namespace engine {
using hal::Bytes;
struct Actor {
    Bytes kind,name,tag,target,ends[2],driver;
    unsigned required,received;
    bool solver,on,mobile,stored,negative;
    int x,y,z;
    Bytes transform[7];
    bool invisible;
    bool locked,pending,active,goal;
    uint32_t age;
};
struct World {
    Actor actors[512];
    uint32_t count,ticks;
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
