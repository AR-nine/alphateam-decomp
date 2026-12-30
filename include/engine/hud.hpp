#pragma once
#include "toolbox.hpp"
#include "menu.hpp"
namespace engine {
class Hud {
    hal::IRenderer& renderer;
    Bytes font;
    unsigned atlas;
    std::vector<Vertex> panels,letters;
    void text(float,float,float,unsigned,const std::string&);
public:
    Hud(Resources,hal::IRenderer&);
    void wires(const Mission&,const Toolbox&,const std::vector<Instance>&,const Matrix&);
    void menu(const Menu&,bool muted);
    void draw(const std::string&,const Mission&,const Toolbox&,const std::vector<Instance>&);
};
}
