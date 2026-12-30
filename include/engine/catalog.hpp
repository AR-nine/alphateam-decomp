#pragma once
#include "world.hpp"
#include "profile.hpp"
#include <algorithm>
#include <sstream>
namespace engine {
// Text in the original FNT2 byte encoding. Only SDL window captions need UTF-8.
class Catalog {
    using Table=std::map<std::string,std::string>;
    Table ru,en;
    std::vector<std::string> order;
    static std::string upper(std::string s){
        for(auto& c:s) if(c>='a' && c<='z') c-=32;
        return s;
    }
    void load(Bytes data,int language){
        if(!data) return;
        std::string s(reinterpret_cast<const char*>(data.data),data.size);
        bool russian=language==1 || (!language && std::count_if(s.begin(),s.end(),[](unsigned char c){return c>=192;})>12);
        auto& target=russian?ru:en;
        std::istringstream lines(s);
        std::string tag,line;
        while(std::getline(lines,line)){
            while(!line.empty() && (line.back()=='\r'||line.back()==' ')) line.pop_back();
            if(line.empty()) continue;
            if(line.size()>4 && line.substr(0,2)=="==" && line.substr(line.size()-2)=="==")
                tag=upper(line.substr(2,line.size()-4));
            else if(!tag.empty()){
                target[tag]=line;tag.clear();
            }
        }
    }
public:
    explicit Catalog(Resources r){
        // Translation fallback for Russian editions sold under the _en suffix.
        std::istringstream names("First Mission|Shortcut|Tricky Maneuver|Warehouse Adventure|Triple Jump|Up and Down|Sliding|Magnetic Trap|The Demolition Expert Joins In|Explosions|Cleanup|Seesaws!|The Secret of Seesaws|Race to Destroy|Fill the Gap|Breakthrough|Division of Labor|Nightmare Train Depot|Entering the Underground Caves|Lasers and Seesaws|Mirror Madness|Double Reflection|Too Many Mirrors|Throw a Rock into the Sky!|Dangerous Barrels|Tangled Up|Magnetic Trap Trouble|The Electric Skeptic|Just in Time|Seesaw Fun|Double Trap|High-Speed Relay|Stay on Track|Free Cam!|Submarine Dock|Cam on Top|Charge Never Tires|Ejection Seat|Rescue Flex|Rope Tricks|Dive into Motion|Computer Assault|Zombie Bait|The Mind Control Center|Polar Dash|Crunch in Action!|Count on Radia|A Charge for Charge|Cam's Challenge|Flex in Action|Control Center");
        for(auto id:{"1010","1020","1030","1040","1050","1060","1065","1070","1080","1085","1090","1095","1100","1110","1120","1130","1135","1140","2010","2020","2030","2040","2050","2060","2070","2080","2090","2100","2110","2120","2130","2140","2150","2160","3010","3020","3030","3040","3050","3060","3070","3080","3090","3100","4010","4020","4030","4040","4050","4060","4070"}){
            order.push_back(std::string("M")+id);
            std::getline(names,en[order.back()+" NAME"],'|');
        }
        std::istringstream units("Dash|Charge|Crunch|Cam|Radia|Flex|Diving Board|Platform|Catapult|Laser Catapult|Trampoline|Pusher|Rocker|Slide|Cannon|Button Generator|Rolling Bomb|Pulse Motor|Electric Motor|Pulley|Weight|Winch|Vertical Mirror|Motor Generator|Stairs|Plumb Bob|Laser Generator|Button Motor|Jumper|Direction Tile|Gearbox|Booster|Portable Lift|Anti-Gravity Lift|Ball|Remote Bomb|Detonator|Laser|Rock|Horizontal Mirror|Ejection Seat|Motor Laser|Training Tile|Seesaw|Helmet Stand|Belt|Power Cord|Rope");
        for(auto id:{"T0011","T0012","T0013","T0014","T0015","T0016","U0004","U0016","U0017","U0022","U0023","U0026","U0027","U0033","U0038","U0045","U0057","U0067","U0071","U0074","U0075","U0078","U0132","U0157","U0164","U0165","U0166","U0175","U0177","U0179","U0181","U0184","U0186","U0188","U0196","U0197A","U0197B","U0198","U0199","U0200","U0201","U0204","U0205","U0206","U0209","CU0001","CU0002","CU0003"})
            std::getline(units,en[std::string(id)+" NAME"],'|');
        en.insert({{"MM NAME","Alpha Team HQ"},{"CREDITS NAME","Credits"},{"M0001 NAME","Mission Briefing"},
            {"M0010 NAME","Training Area"},{"M0020 NAME","Power Sockets and Cords"},{"M0030 NAME","Belts and Drive Wheels"},{"M0040 NAME","Ropes and Eyelets"},
            {"COMPOUND 1 NAME","Ogel's Island"},{"COMPOUND 2 NAME","Underground Caves"},{"COMPOUND 3 NAME","Underwater Factory"},{"COMPOUND 4 NAME","Polar Command Base"}});
        for(auto file:{"SPACES_EN.TXT","UNITS_EN.TXT","ETC_EN.TXT","BRIEFING_EN.TXT","CREDITS_EN.TXT"}){
            load(r.get("Locale_en.pac",file),0);
            load(r.get("Locale_ru.pac",file),1);
            load(r.get("English/Locale_en.pac",file),2);
        }
    }
    std::string get(std::string key,bool russian,std::string backup={}) const {
        auto& values=russian?ru:en;
        auto it=values.find(upper(key));
        return it==values.end()?backup:it->second;
    }
    // Some discs install only one language under the _en suffix.
    std::string message(const std::string& key,bool russian,std::string backup={}) const {
        auto value=get(key,russian);
        return value.empty()?get(key,!russian,backup):value;
    }
    static std::string id(std::string file){return upper(file.substr(0,file.find_first_of("._")));}
    std::string episode(int n,bool russian) const {
        return get("Compound "+std::to_string(n)+" name",russian,russian?cp1251("Обучение"):"Training");
    }
    std::string mission(std::string file,bool russian,bool numbered=true) const {
        auto key=id(file);
        auto title=get(key+" name",russian);
        if(title.empty()) title=(russian?cp1251("Демонстрация "):"Demo ")+(key.size()>4?key.substr(4,2):"");
        auto it=std::find(order.begin(),order.end(),key);
        if(numbered && it!=order.end()) title=std::to_string(1+(it-order.begin()))+". "+title;
        if(upper(file).find("_SOLVED")!=file.npos) title+=russian?cp1251(" (решение)"):" (solution)";
        return title;
    }
    std::string unit(std::string key,bool russian) const {
        auto name=get(key+" name",russian,russian?cp1251("Устройство"):"Device");
        if(!name.empty() && name.back()=='.') name.pop_back();
        return name;
    }
    static std::string utf8(const std::string& bytes){
        std::string out;
        for(unsigned char b:bytes){
            if(b<128){out+=char(b);continue;}
            unsigned code=b>=192?1040+b-192:b==168?1025:b==184?1105:63;
            if(code==63) out+='?';
            else {out+=char(192+(code>>6));out+=char(128+(code&63));}
        }
        return out;
    }
};
}
