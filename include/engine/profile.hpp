#pragma once
#include "hal/options.hpp"
#include <map>
#include <string>
#include <vector>
namespace engine {
struct Profile {
    hal::Options options;
    bool russian=true,effects=true,mute=false;
    int volume=75;
    std::map<std::string,int> stars;
    bool award(const std::string& mission);
    static bool campaign(const std::string&);
    std::string encode() const;
    bool legacy(const std::string&);
    bool decode(const std::string&);
};
std::string successor(const std::vector<std::string>&,std::string level);
std::string cp1251(const std::string& utf8);
}
