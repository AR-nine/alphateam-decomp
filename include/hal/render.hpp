#pragma once
#include <array>
#include <vector>
#include "hal.hpp"
namespace hal {
using Matrix=std::array<float,16>;
struct Vertex {
    float x,y,z,nx,ny,nz,u,v,s,t,r,g,b,a;
};
struct Image {
    unsigned width,height;
    std::vector<uint8_t> rgba;
};
Image decodeTga(Bytes bytes,int colorKey=0xff00ff);
struct IRenderer {
    virtual unsigned texture(const Image&)=0;
    virtual unsigned geometry(const std::vector<Vertex>&)=0;
    virtual void update(unsigned,const std::vector<Vertex>&)=0;
    virtual void overlay(unsigned texture,const std::vector<Vertex>&)=0;
    virtual void begin(const Matrix& camera)=0;
    virtual void draw(unsigned mesh,unsigned texture,unsigned lightMap,
                      const Matrix& model,float glow)=0;
    virtual ~IRenderer()=default;
};
}
