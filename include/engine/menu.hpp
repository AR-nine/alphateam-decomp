#pragma once
#include "hal/hal.hpp"
#include "profile.hpp"
#include "layout.hpp"
#include <string>
#include <vector>
namespace engine {
enum class Screen { Game, Headquarters, Settings, Brief, Victory, Failure };
struct Panel {
    Screen screen=Screen::Game;
    int selected=0;
    void show(Screen next){screen=next;selected=0;}
    int pick(const hal::Input& input,int count);
    std::vector<std::string> buttons(bool muted,bool effects,bool russian=false,int volume=75) const;
};
struct Menu {
    enum class Action { None, Resume, Restart, Choose, Quit };
    static constexpr int rows=8;
    const std::vector<std::string>& levels;
    std::vector<int> matches;
    int cursor=0,episode=0,offset=0;
    int story=0;
    float mouseX=0,mouseY=0;
    const Layout* layout=nullptr;
    bool open=false;
    explicit Menu(const std::vector<std::string>& names):levels(names){}
    int first() const {return offset;}
    int choice() const {return matches.at(cursor);}
    void filter(int group,int current);
    Action input(const hal::Input&,int current);
};
}
