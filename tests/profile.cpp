#include "hal/save.hpp"
#include "engine/profile.hpp"
#include <stdexcept>
using namespace engine;
void check(bool ok){if(!ok) throw std::runtime_error("profile regression");}
int main(){
    Profile p;
    p.volume=25;p.effects=false;p.russian=false;p.mute=true;
    check(p.award("M1010.PUZ") && !p.award("M1010.PUZ"));
    for(auto s:{"MM.PUZ","M1010_SOLVED.PUZ","M0010.PUZ","M1ABC.PUZ"}) check(!p.award(s));
    auto path=std::filesystem::path("test-profile.json");
    check(hal::writeProfile(path,p.encode()));
    check(p.award("M3010.PUZ") && hal::writeProfile(path,p.encode()));
    std::string data;
    check(hal::readProfile(path,data));
    std::filesystem::remove(path);
    Profile q;
    check(q.decode(data) && q.stars==p.stars && !q.effects && !q.russian && q.volume==25 && q.mute);
    for(auto bad:{"ALPHA 8 0 50 1 0 0 END","ALPHA 1 0 200 1 0 0 END","ALPHA 1 0 50 1 0 1 M1010.PUZ 1"})
        check(!q.decode(bad) && q.encode()==data);
    check(data.front()=='{' && data.find("\"stars\": 2")!=std::string::npos);
    auto legacy=data;
    legacy.erase(legacy.find(", 0, 4]"),6);
    check(q.decode(legacy) && q.options.fps()==60 && !q.options.v[hal::ShowFps]);
    for(int i=0;i<7;++i){
        Profile custom;
        custom.options.v[hal::ShowFps]=1;
        custom.options.v[hal::FrameLimit]=i;
        check(q.decode(custom.encode()) && q.options.fps()==hal::Options::rates[i] && q.options.v[hal::ShowFps]);
    }
    check(q.decode(data));
    Profile old;
    check(old.legacy("ALPHA 1 0 25 0 1 2 M1010.PUZ 1 M3010.PUZ 1 END") && old.encode()==data);
    check(!old.legacy("ALPHA 1 0 50 1 0 1 M1010.PUZ 1"));
    for(auto bad:{data.substr(0,data.size()-2),data+"false",
                  std::string(data).replace(data.find("M3010"),5,"M1010"),
                  std::string(data).replace(data.find("25"),2,"125"),
                  std::string(data).replace(data.find("EN"),2,"ZZ"),
                  std::string(data).replace(data.find("\"stars\": 2"),10,"\"stars\": 1")})
        check(!q.decode(bad) && q.encode()==data);
    check(q.decode(R"({"completed":[],"effects":true,"language":"RU","mute":false,"stars":0,"version":2,"volume":0})"));
    check(q.russian && q.volume==0 && q.stars.empty());
    q.options.v[hal::Dead]=40;
    q.options.v[hal::Music]=55;
    q.options.v[hal::Msaa]=3;
    q.options.bindings[1]=551;
    q.options.bindings[15]=524;
    Profile copy;
    check(copy.decode(q.encode()) && copy.options.v==q.options.v && copy.options.bindings==q.options.bindings);
    auto good=copy.encode();
    q.options.v[hal::Dead]=41;
    check(!copy.decode(q.encode()) && copy.encode()==good);
    q.options.v[hal::Dead]=5;
    q.options.bindings[0]=562;
    check(!copy.decode(q.encode()) && copy.encode()==good);
    std::vector<std::string> levels={"M1010.PUZ","M1010_SOLVED.PUZ","M1020.PUZ","M2010.PUZ","MM.PUZ"};
    check(successor(levels,levels[0])==levels[2] && successor(levels,levels[1])==levels[2]);
    check(successor(levels,levels[2])==levels[3] && successor(levels,levels[3])=="MM.PUZ");
    check(cp1251(u8"Язык")=="\xdf\xe7\xfb\xea");
}
