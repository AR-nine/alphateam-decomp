#pragma once
#include "toolbox.hpp"
#include "menu.hpp"
#include "catalog.hpp"
#include "settings.hpp"
namespace engine {
class Hud {
    hal::IRenderer& renderer;
    Bytes font;
    unsigned atlas,second;
    Resources assets;

    std::map<std::string,unsigned> art;
    std::vector<Vertex> extended;
    std::vector<Vertex> skin;
    void tile(float,float,float,float,float,float,float,float);
    void plate(float,float,float,float,bool=false);
    void chrome();
    void picture(std::string,float,float,float,float);
    std::string localized(std::string,const std::string&);
    void paragraph(float,float,float,float,float,unsigned,std::string);
    void flush();
    std::vector<Vertex> panels,letters;
    void text(float,float,float,unsigned,const std::string&);
public:
    Layout layout;
    Catalog catalog;
    void centered(Rect,float,unsigned,const std::string&);
    void cue(hal::IAudio&,const std::string&);
    bool debug=false;
    int hot=-1;
    float cursorX=0,cursorY=0;
    bool pad=false;
    static int hit(float x,float y){
        float u=(x+1)*576-166,v=(1-y)*360;
        return u>=0 && u<800 && int(u)%160<154 && v>=6 && v<42?int(u)/160:-1;
    }
    void settings(const Settings&,const hal::Host&);
    void fade(float);
    void marker(const Toolbox&,const Matrix&,bool);
    const Profile* profile=nullptr;
    Hud(Resources,hal::IRenderer&);
    void panel(const Panel&,const std::string&,bool,bool,const std::vector<Instance>&);
    void wires(const Mission&,const Toolbox&,const std::vector<Instance>&,const Matrix&);
    void menu(const Menu&,bool muted);
    void draw(const std::string&,const Mission&,const Toolbox&,const std::vector<Instance>&);
};
}
