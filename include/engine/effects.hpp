#pragma once
#include "toolbox.hpp"
namespace engine {
struct Effects {
    hal::Atmosphere air;
    std::vector<Vertex> triangles;
    explicit Effects(Bytes);
    void update(const Mission&,const Toolbox&,const std::vector<Instance>&,const Scene&);
};
}
