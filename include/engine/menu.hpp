#pragma once
#include "hal/hal.hpp"
#include <string>
#include <vector>
namespace engine {
struct Menu {
    enum class Action { None, Resume, Restart, Choose, Quit };
    static constexpr int rows=8;
    const std::vector<std::string>& levels;
    std::vector<int> matches;
    int cursor=0,episode=0;
    bool open=false;
    explicit Menu(const std::vector<std::string>& names):levels(names){}
    int first() const {return cursor/rows*rows;}
    int choice() const {return matches.at(cursor);}
    void filter(int group,int current);
    Action input(const hal::Input&,int current);
};
}
