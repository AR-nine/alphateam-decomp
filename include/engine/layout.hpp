#pragma once
#include "world.hpp"
#include <map>
#include <sstream>
#include <vector>
namespace engine {
struct Rect {
    float x=0,y=0,w=0,h=0;
    bool has(float u,float v) const {return u>=x && v>=y && u<x+w && v<y+h;}
};
struct Layout {
    std::map<std::string,Rect> boxes;
    std::map<std::string,std::string> sounds;
    std::vector<std::string> cards;
    std::map<std::string,std::string> images;
    std::map<std::string,std::vector<std::string>> groups;
    explicit Layout(Bytes data){
        if(!data) return;
        std::istringstream file(std::string(reinterpret_cast<const char*>(data.data),data.size));
        std::string line,group;
        while(std::getline(file,line)){
            std::istringstream row(line);
            std::string type,id;
            if(!(row>>type>>id)) continue;
            float x,y,w,h;
            if(type=="Group") group=id;
            if(type=="Sound"){
                auto a=line.find('"'),b=line.rfind('"');
                if(a<b) sounds[id]=line.substr(a+1,b-a-1);
            }
            // Coordinates are normalized from the lower left on a 4:3 canvas.
            if(type.find("Button")!=type.npos && row>>x>>y>>w>>h)
                boxes[id]={96+960*x,720*(1-y-h),960*w,720*h};
            if(type=="NoClickButton"){
                auto a=line.find('"'),b=line.rfind('"');
                if(a<b){
                    auto image=line.substr(a+1,b-a-1);
                    for(auto& c:image) if(c>='a' && c<='z') c-=32;
                    images[id]=image;
                }
            }
            if(type=="Draw" && row>>x>>y){
                groups[group].push_back(id);
                auto r=boxes[id];
                r.x=96+960*x;r.y=720*(1-y)-r.h;
                boxes[group+"/"+id]=r;
                if(group.find("SM_Menu")==0 && id.find("SM_M")==0) cards.push_back(id.substr(3));
            }
        }
    }
    Rect box(const std::string& id) const {
        auto it=boxes.find(id);
        return it==boxes.end()?Rect{}:it->second;
    }
    static const char* hq(int i){
        const char* names[]={"MenuAdventureButton","MenuSingleMissionsButton","MenuOptionsButton","MenuExitButton"};
        return names[i];
    }
    int home(float x,float y) const {
        for(int j=0;j<4;++j) if(box(std::string("MenuHQGroup/")+hq(j)).has(x,y)) return j;
        return -1;
    }
    Rect card(int i) const {
        if(i<0 || i>=int(cards.size())) return {};
        return box("SM_Menu"+std::to_string(1+i/6)+"/SM_"+cards[i]);
    }
};
}
