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
    void console(bool go,bool enabled);
    void picture(std::string,float,float,float,float);
    std::string localized(std::string,const std::string&);
    void paragraph(float,float,float,float,float,unsigned,std::string);
    void flush();
    std::vector<Vertex> panels,letters;
    void text(float,float,float,unsigned,const std::string&);
public:
    // Optional FNT2 ink bounds for frame verification, in HUD coordinates.
    std::vector<Rect>* textBounds=nullptr;
    void pointer(){picture("CURSOR_SELECT.TGA",576*(1+cursorX)-14,360*(1-cursorY)-14,28,28);}
    Layout layout;
    Catalog catalog;
    void centered(Rect,float,unsigned,const std::string&);
    void cue(hal::IAudio&,const std::string&);
    bool debug=false,objective=false;
    void subtitle(const std::string&);
    void caption(const std::string&);
    int hot=-1,pressed=-1;
    float cursorX=0,cursorY=0;
    bool smart=true,pad=false,describing=false,rack=false,expanded=false,planning=true;
    const Scene* scene=nullptr;
    void miniature(const Model&,Rect);
    static const char* resultButton(bool won,int j){
        const char* reward[]={"MenuRewardContinueButton","MenuRewardInstantReplayButton","MenuRewardReturnHQButton"};
        return won?reward[j]:j?"MenuAbortReturnHQButton":"MenuAbortTryAgainButton";
    }
    static Rect context(ScreenPoint p){
        float x=576*(1+p.x),y=360*(1-p.y);
        if(!p.valid || x<0 || x>1152 || y<0 || y>610) return {};
        return {std::clamp(x-130,6.f,886.f),y>114?y-106:y+32,260,62};
    }
    Rect popup{};
    int contextHit(float x,float y) const {
        float u=576*(x+1),v=360*(1-y);
        return popup.w && popup.has(u,v)?int((u-popup.x)/52):-1;
    }
    Rect slot(int i) const {return {249.f+72*i,611,72,98};}
    Rect control(int i) const {
        if(i==0 || i==4) return {i?56.f:989.f,619,84,84};
        if(i==3) return {938,633,42,42};
        if(i==7) return {172,632,44,44};
        if((!planning && smart) || rack || describing) return {};
        if(i==1) return layout.box("PrevCam");
        if(i==2) return layout.box("NextCam");
        if(i==5) return layout.box("Nav_InOut");
        return layout.box("Nav_Pivot");
    }
    int hit(float x,float y) const {
        for(int j=0;j<8;++j) if(control(j).w && control(j).has((1+x)*576,(1-y)*360)) return j;
        return -1;
    }
    void settings(const Settings&,const hal::Host&);
    void fps(unsigned);
    void fade(float);
    void credits(unsigned page);
    void contextMenu(const Toolbox&,const Matrix&,bool,float,float);
    void marker(const Toolbox&,const Matrix&,bool);
    const Profile* profile=nullptr;
    Hud(Resources,hal::IRenderer&);
    void panel(const Panel&,const std::string&,bool,bool,const std::vector<Instance>&);
    void wires(const Mission&,const Toolbox&,const std::vector<Instance>&,const Matrix&);
    void menu(const Menu&,bool muted);
    void draw(const std::string&,const Mission&,const Toolbox&,const std::vector<Instance>&);
};
}
