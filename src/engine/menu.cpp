#include "engine/menu.hpp"
#include <algorithm>
namespace engine {
void Menu::filter(int group,int current){
    episode=group;
    cursor=0;
    matches.clear();
    for(int i=0;i<int(levels.size());++i){
        auto& n=levels[i];
        if(group && (n.size()<2 || n[0]!='M' || n[1]!='0'+group)) continue;
        if(i==current) cursor=int(matches.size());
        matches.push_back(i);
    }
}
Menu::Action Menu::input(const hal::Input& in,int current){
    if(in.menu){
        open=!open;
        if(open) filter(0,current);
        return open?Action::None:Action::Resume;
    }
    if(!open) return Action::None;
    if(in.reset) return Action::Restart;
    if(in.slot>=1 && in.slot<=4) filter(in.slot,current);
    if(in.all) filter(0,current);
    if(in.horizontal) filter((episode+in.horizontal+5)%5,current);
    int n=int(matches.size());
    if(in.click){
        float x=(in.x+1)*576,y=(1-in.y)*360;
        if(x>=246 && x<906 && y>=154 && y<196){
            filter(int((x-246)/132),current);
            return Action::None;
        }
        if(x>=246 && x<906 && y>=209 && y<529){
            int row=first()+int((y-209)/40);
            if(row<n){cursor=row;return Action::Choose;}
        }
        if(y>=538 && y<575 && n){
            if(x>=246 && x<366) cursor=first()?first()-rows:((n-1)/rows)*rows;
            if(x>=786 && x<906) cursor=first()+rows>=n?0:first()+rows;
        }
        if(x>=246 && x<906 && y>=588 && y<634){
            if(x<466){open=false;return Action::Resume;}
            if(x<686) return Action::Restart;
            return Action::Quit;
        }
    }
    if(n){
        if(in.page) cursor=(first()/rows+in.page+(n+rows-1)/rows)%((n+rows-1)/rows)*rows;
        int step=in.vertical+in.cycle-std::clamp(in.zoom,-1,1);
        cursor=((cursor+step)%n+n)%n;
        if(in.activate) return Action::Choose;
    }
    return Action::None;
}
}
