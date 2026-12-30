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
    auto path=std::filesystem::path("test-profile.dat");
    check(hal::writeProfile(path,p.encode()));
    check(p.award("M3010.PUZ") && hal::writeProfile(path,p.encode()));
    std::string data;
    check(hal::readProfile(path,data));
    std::filesystem::remove(path);
    Profile q;
    check(q.decode(data) && q.stars==p.stars && !q.effects && !q.russian && q.volume==25 && q.mute);
    for(auto bad:{"ALPHA 8 0 50 1 0 0 END","ALPHA 1 0 200 1 0 0 END","ALPHA 1 0 50 1 0 1 M1010.PUZ 1"})
        check(!q.decode(bad) && q.encode()==data);
    std::vector<std::string> levels={"M1010.PUZ","M1010_SOLVED.PUZ","M1020.PUZ","M2010.PUZ","MM.PUZ"};
    check(successor(levels,levels[0])==levels[2] && successor(levels,levels[1])==levels[2]);
    check(successor(levels,levels[2])==levels[3] && successor(levels,levels[3])=="MM.PUZ");
    check(cp1251(u8"Язык")=="\xdf\xe7\xfb\xea");
}
