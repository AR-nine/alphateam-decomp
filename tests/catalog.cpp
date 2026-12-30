#include "engine/catalog.hpp"
#include "engine/menu.hpp"
#include "hal/host.hpp"
#include <cstdio>
#include <set>
using namespace engine;
#define REQUIRE(x) do {if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}}while(false)
int main(int argc,char** argv){
    REQUIRE(argc==2);
    auto disk=hal::mount(argv[1]);
    Resources resources{*disk};
    Catalog c(resources);
    Layout layout(resources.get("Etc.pac","UILAYOUT.TXT"));
    std::vector<std::string> names;
    REQUIRE(hal::listMembers(disk->read("Etc.pac"),[](Bytes id,void* ctx){
        std::string name(reinterpret_cast<const char*>(id.data),id.size);
        for(auto& ch:name) if(ch>='a' && ch<='z') ch-=32;
        if(name.size()>4 && name.substr(name.size()-4)==".PUZ")
            static_cast<std::vector<std::string>*>(ctx)->push_back(name);
    },&names));
    REQUIRE(names.size()==111);
    for(bool ru:{true,false}){
        std::set<std::string> titles,episodes;
        for(int i=1;i<=4;++i){
            auto ep=c.episode(i,ru);
            REQUIRE(!ep.empty() && ep.find(".PUZ")==ep.npos && ep!=c.episode(0,ru));
            episodes.insert(ep);
        }
        REQUIRE(episodes.size()==4);
        for(auto& name:names){
            auto title=c.mission(name,ru,false);
            REQUIRE(!title.empty() && title.find(".PUZ")==title.npos);
            if(Profile::campaign(name)){
                auto key=Catalog::id(name);
                REQUIRE(!c.message(key+" goal",ru).empty());
                REQUIRE(resources.get("Locale_en.pac",(key+"_EN.DDS").c_str()).size>18);
                REQUIRE(title.find(key)==title.npos && title==c.get(key+" NAME",ru));
                REQUIRE(std::find(layout.cards.begin(),layout.cards.end(),key)!=layout.cards.end());
                titles.insert(title);
            }
        }
        REQUIRE(titles.size()==51);
        for(int j=1;j<=6;++j) REQUIRE(!c.get("T001"+std::to_string(j)+" NAME",ru).empty());
        REQUIRE(!c.get("U0179 NAME",ru).empty());
        REQUIRE(!c.message("U0179 desc",ru).empty());
        for(int j=1;j<=4;++j){
            REQUIRE(!c.message("M00"+std::to_string(j)+"0 goal",ru).empty());
            REQUIRE(!c.message("M"+std::to_string(j)+"010 adventure load",ru).empty());
        }
    }
    REQUIRE(layout.home(576,210)==0 && layout.home(576,403)==3);
    REQUIRE(layout.box("GoStop").has(950,650));
    REQUIRE(layout.box("Menu").has(190,650));
    Menu menu(names);menu.layout=&layout;menu.open=true;menu.filter(0,-1);
    for(int j=0;j<int(layout.cards.size());++j){
        REQUIRE(menu.matches.at(j)>=0);
        auto r=layout.card(j);
        REQUIRE(r.w>0 && r.h>0);
        menu.offset=j/6*6;
        hal::Input i{};i.click=true;i.x=(r.x+r.w/2)/576-1;i.y=1-(r.y+r.h/2)/360;
        auto action=menu.input(i,0);
        REQUIRE(menu.cursor==j);
        if(layout.cards[j]=="M0001"){REQUIRE(menu.story==1);menu.story=0;}
        else REQUIRE(action==Menu::Action::Choose);
    }
    std::puts("51 missions, 4 episodes, 111 scene labels, RU + EN");
}
