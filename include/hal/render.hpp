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
struct Atmosphere {
    std::array<float,4> sky{.035f,.065f,.12f,1},fog{};
    std::array<float,32> lights{},colors{};
    std::array<float,4> fill{.68f,.68f,.68f,.46f};
    float time=0;
};
struct IRenderer {
    virtual void upload(unsigned,const Image&)=0;
    virtual void environment(const Atmosphere&) {}
    virtual void sprites(unsigned,const std::vector<Vertex>&) {}
    virtual void effects(const std::vector<Vertex>&) {}
    virtual void surface(int) {}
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
