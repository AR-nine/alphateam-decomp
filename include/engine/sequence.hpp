#pragma once
#include "world.hpp"
#include <sstream>
#include <map>
#include <vector>
#include <algorithm>
namespace engine {
struct Subtitles {
    std::map<std::string,std::map<unsigned,std::string>> tracks;
    explicit Subtitles(Bytes bytes){
        if(!bytes) return;
        std::istringstream lines(std::string(reinterpret_cast<const char*>(bytes.data),bytes.size));
        std::string line,name,body;
        while(std::getline(lines,line)){
            if(!line.empty() && line.back()=='\r') line.pop_back();
            std::istringstream row(line);
            unsigned tick;
            if(row>>name>>tick && std::getline(row>>std::ws,body) && !body.empty())
                tracks[name][tick]=body;
        }
    }
    std::string at(const std::string& name,unsigned tick) const {
        auto track=tracks.find(name);
        if(track==tracks.end()) return {};
        auto next=track->second.upper_bound(tick);
        return next==track->second.begin()?std::string{}:std::prev(next)->second;
    }
};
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
            add(rant && i>1?outro:intro,id+"OGEL"+std::to_string(i));
        add(outro,id+"OUTRO");
    }
};
}
