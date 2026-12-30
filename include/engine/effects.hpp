#pragma once
#include "toolbox.hpp"
namespace engine {
struct Effects {
    bool shadows=true,particles=true;
    hal::Atmosphere air;
    std::vector<Vertex> triangles;
    unsigned blue=0;
    std::map<std::string,unsigned> sprites;
    unsigned explosionFrames=0;
    void render(hal::IRenderer&,Resources,const Matrix&,const Mission&,const Scene&);
    std::vector<Vertex> coronas;
    explicit Effects(Bytes);
    void tvLamp(const Matrix&,const Matrix&,const Model&);
    void update(const Mission&,const Toolbox&,const std::vector<Instance>&,const Scene&);
};
}
