#pragma once
#include "mission.hpp"
namespace engine {
class Toolbox {
    Mission& mission;
    const std::vector<Instance>& objects;
    struct Point {float x,y,z;};
    std::vector<Point> slots;
    std::vector<Platform> floors;
    bool locate(float,float,const Matrix&,Point&) const;
public:
    Point cell{};
    int hint=0,hover=-1,pointed=-1;
    float angle=0,lens=1;
    bool rackInput=true;
    void preview(const hal::Input&,const Matrix&);
public:
    std::vector<unsigned> route;
    const auto& targets() const {return slots;}
    const auto& platforms() const {return floors;}
    int selected=-1;
    ScreenPoint anchor(const Matrix& v) const {
        if(selected<0 || selected>=int(mission.inventory().size())) return {};
        auto& o=objects[mission.inventory()[selected]];
        if(o.visible) return project(v,o.x,o.y,o.z+4);
        return hint?project(v,cell.x,cell.y,cell.z+4):ScreenPoint{};
    }
    void contextAction(int action);
    bool invalid=false,linkMode=false;
    static constexpr int perPage=9;
    int first() const {return selected<0?0:selected/perPage*perPage;}
    Toolbox(Mission&,const std::vector<Instance>&,const Scene&);
    void handle(const hal::Input&,const Matrix&);
};
}
