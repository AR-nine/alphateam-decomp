#pragma once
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
    virtual void present()=0;
    virtual ~IWindow()=default;
};
struct Input { bool quit, activate; int dx,dy; };
struct IInput {
    virtual Input poll()=0;
    virtual ~IInput()=default;
};
struct IRenderer {
    virtual void begin()=0;
    virtual void triangle(const float* xy)=0;
    virtual void marker(float x,float y,float brightness,bool active)=0;
    virtual ~IRenderer()=default;
};
struct IAudio {
    virtual bool play(Bytes pcm)=0;
    virtual ~IAudio()=default;
};
uint32_t word(const uint8_t*);
bool equal(Bytes,const char*);
Bytes member(Bytes,const char*);
}
