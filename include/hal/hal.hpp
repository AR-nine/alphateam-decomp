#pragma once
#include "pad.hpp"
#include <stdint.h>
namespace hal {
struct Bytes {
    const uint8_t* data;
    uint32_t size;
    explicit operator bool() const { return data && size; }
};
struct IFileSystem {
    virtual Bytes read(const char* path)=0;
    protected: ~IFileSystem()=default;
};
struct IWindow {
    virtual void title(const char* text)=0;
    virtual void present()=0;
    virtual void capture(const char* path)=0;
    virtual ~IWindow()=default;
};
struct Input { bool quit,activate,reset,click; int dx,dy,zoom; float x,y; int page,slot,cycle; bool remove,rotate,cancel,put,reverse,link,menu,all,mute,debug; int vertical,horizontal;
    float panX=0,panY=0,orbit=0,tilt=0;
    int turn=0,held=0,preset=0;
    bool leftHeld=false,centerView=false,pointerInside=false,rightClick=false,rotateKey=false;
    float dragX=0,dragY=0,lookX=0,lookY=0,dolly=0;
    int scan=0;
    std::array<unsigned char,512> keys{};
    Pad pad{};
    bool usingPad=false;
    bool director=false,home=false,help=false; };
struct IInput {
    virtual Input poll()=0;
    virtual ~IInput()=default;
};
struct IAudio {
    virtual bool play(Bytes pcm)=0;
    virtual bool narration(Bytes) {return false;}
    virtual void ambient(Bytes,float) {}
    virtual unsigned movieBytes() const=0;
    virtual bool music(Bytes pcm,bool repeat=true)=0;
    virtual ~IAudio()=default;
};
uint32_t word(const uint8_t*);
bool equal(Bytes,const char*);
using Visit=void(*)(Bytes,void*);
bool listMembers(Bytes,Visit,void*);
Bytes member(Bytes,const char*);
}
