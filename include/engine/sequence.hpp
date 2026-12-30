#pragma once
#include "world.hpp"
#include <sstream>
#include <vector>
#include <algorithm>
namespace engine {
struct Sequence {
    struct Clip {std::string name; Bytes pcm; unsigned ticks;};
    std::vector<Clip> intro,outro;
    std::string ambience;
    float volume=0;
    bool endGame=false;
    Sequence(Resources assets,Bytes puzzle,std::string id){
        id=id.substr(0,id.find_first_of("._"));
        std::istringstream stream(std::string(reinterpret_cast<const char*>(puzzle.data),puzzle.size));
        std::string line;
        bool rant=false;
        while(std::getline(stream,line)){
            if(line.find("option EndGame")==0) endGame=true;
            if(line.find("option OgelRant")==0) rant=true;
            if(line.find("option AmbientSound;")!=0 && line.find("Option AmbientSound;")!=0) continue;
            std::istringstream fields(line.substr(20));
            std::getline(fields,ambience,';');
            fields>>volume;
            for(auto& c:ambience) if(c>='a' && c<='z') c-=32;
            ambience+=".DDS";
        }
        auto add=[&](std::vector<Clip>& queue,std::string name){
            name+="_EN.DDS";
            auto b=assets.get("Locale_en.pac",name.c_str());
            if(!b || b.size<=18) return;
            auto rate=hal::word(b.data+8);
            if(rate!=44100 && rate!=88200) return;
            queue.push_back({name,b,unsigned(((b.size-18)*60ull+rate-1)/rate)});
        };
        if(id=="CREDITS") add(intro,"MMOUTRO1");
        add(intro,id+"LOAD");
        for(unsigned i=1;i<=3;++i)
            add(rant?outro:intro,id+"OGEL"+std::to_string(i));
        add(outro,id+"OUTRO");
    }
};
}
