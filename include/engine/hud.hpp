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
    bool smart=true,pad=false;
    const Scene* scene=nullptr;
    void miniature(const Model&,Rect);
    static const char* resultButton(bool won,int j){
        const char* reward[]={"MenuRewardContinueButton","MenuRewardInstantReplayButton","MenuRewardReturnHQButton"};
        return won?reward[j]:j?"MenuAbortReturnHQButton":"MenuAbortTryAgainButton";
    }
    Rect slot(int i) const {return {249.f+72*i,611,72,98};}
    Rect control(int i) const {
        if(i==0 || i==4) return layout.box(i?"Menu":"GoStop");
        return {975.f+52*(i-1),17,46,46};
    }
    int hit(float x,float y) const {
        for(int j=0;j<5;++j) if(control(j).has((1+x)*576,(1-y)*360)) return j;
        return -1;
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
