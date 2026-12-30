#pragma once
#include "mission.hpp"
namespace engine {
class Toolbox {
    Mission& mission;
    const std::vector<Instance>& objects;
    struct Point {float x,y,z;};
    std::vector<Point> slots;
    std::vector<std::array<Point,3>> floors;
    bool drop(unsigned,float,float,const Matrix&);
public:
    int selected=-1;
    bool invalid=false;
    static constexpr int perPage=9;
    int first() const {return selected<0?0:selected/perPage*perPage;}
    Toolbox(Mission&,const std::vector<Instance>&,const Scene&);
    void handle(const hal::Input&,const Matrix&);
};
}
