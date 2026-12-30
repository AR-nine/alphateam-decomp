#include "engine/menu.hpp"
#include <algorithm>
namespace engine {
int Panel::pick(const hal::Input& in,int count){
    if(count<=0) return -1;
    selected=(selected+count+in.vertical+in.cycle)%count;
    if(in.click){
        float x=(in.x+1)*576,y=(1-in.y)*360;
        if(screen==Screen::Brief) return x>=307 && x<847 && y>=499 && y<544?selected=int((x-307)/180):-1;
        y-=365;
        if(x>=66 && x<416 && y>=0 && y<66*count && int(y)%66<54)
            return selected=int(y)/66;
    }
    return in.activate?selected:-1;
}
std::vector<std::string> Panel::buttons(bool muted,bool effects,bool russian,int volume) const {
    auto value=std::to_string(volume)+"%"+(muted?" [M]":"");
    if(russian){
        auto ru=cp1251;
        switch(screen){
        case Screen::Headquarters:return {ru(u8"НОВАЯ ИГРА"),ru(u8"ВЫБОР МИССИИ"),ru(u8"НАСТРОЙКИ"),ru(u8"ВЫХОД")};
        case Screen::Settings:return {ru(u8"ГРОМКОСТЬ   ")+value,ru(effects?u8"ЭФФЕКТЫ   ВКЛ":u8"ЭФФЕКТЫ   ВЫКЛ"),ru(u8"ЯЗЫК   RU"),ru(u8"НАЗАД")};
        case Screen::Brief:return {ru(u8"НАЧАТЬ МИССИЮ"),ru(u8"СПИСОК МИССИЙ"),ru(u8"В ШТАБ")};
        case Screen::Victory:return {ru(u8"СЛЕДУЮЩАЯ МИССИЯ"),ru(u8"ПОВТОРИТЬ"),ru(u8"В ШТАБ")};
        case Screen::Failure:return {ru(u8"ПОВТОРИТЬ"),ru(u8"ИЗМЕНИТЬ ПЛАН"),ru(u8"В ШТАБ")};
        default:return {};
        }
    }

    switch(screen){
    case Screen::Headquarters:return {"NEW GAME","SELECT MISSION","SETTINGS","EXIT"};
    case Screen::Settings:return {"VOLUME    "+value,effects?"EFFECTS    HIGH":"EFFECTS    LOW","LANGUAGE    EN","BACK"};
    case Screen::Brief:return {"START MISSION","MISSION LIST","HEADQUARTERS"};
    case Screen::Victory:return {"NEXT MISSION","REPLAY","HEADQUARTERS"};
    case Screen::Failure:return {"RETRY","EDIT PLAN","HEADQUARTERS"};
    default:return {};
    }
}
void Menu::filter(int group,int current){
    episode=group;
    cursor=offset=0;
    matches.clear();
    if(layout && !layout->cards.empty()){
        for(auto& key:layout->cards){
            auto it=std::find(levels.begin(),levels.end(),key=="M0001"?"M0010.PUZ":key=="M4069"?"CREDITS.PUZ":key+".PUZ");
            int index=it==levels.end()?-1:int(it-levels.begin());
            if(index==current) cursor=int(matches.size());
            matches.push_back(index);
        }
        if(matches[cursor]<0) ++cursor;
        offset=cursor/6*6;
        return;
    }
    for(int i=0;i<int(levels.size());++i){
        auto& n=levels[i];
        if(group==5){
            if(n.size()!=9 || n.compare(0,3,"M00")!=0 || n[3]<'1' || n[3]>'4' || n[4]!='0') continue;
        } else if(group && (n.size()<2 || n[0]!='M' || n[1]!='0'+group)) continue;
        if(i==current) cursor=int(matches.size());
        matches.push_back(i);
    }
    offset=std::max(0,cursor-rows+1);
}
Menu::Action Menu::input(const hal::Input& in,int current){
    if(in.menu && story){story=0;return Action::None;}
    if(in.menu){
        open=!open;
        if(open) filter(0,current);
        return open?Action::None:Action::Resume;
    }
    if(!open) return Action::None;
    if(in.reset) return Action::Restart;
    if(layout && !layout->cards.empty()){
        int n=int(matches.size());
        if(story){
            std::string group=std::string("BriefingPage")+(story<10?"0":"")+std::to_string(story)+"/";
            auto pressed=[&](const char* key){return in.click && layout->box(group+key).has((1+in.x)*576,(1-in.y)*360);};
            if(pressed("BriefingQuit")) story=0;
            else if(pressed("BriefingBack") || in.horizontal<0) story=std::max(1,story-1);
            else if(pressed("BriefingNext") || in.horizontal>0 || in.activate) story=(story+1)%15;
            return Action::None;
        }
        int jump=in.page-in.zoom+int(in.pad.hit(hal::RB))-in.pad.hit(hal::LB);
        int delta=jump?6*jump:in.horizontal+3*in.vertical+in.cycle;
        int target=cursor;
        if(delta) target=((cursor+delta)%n+n)%n;
        if(in.slot>=1 && in.slot<=5){
            for(int j=0;j<n;++j) if(layout->cards[j][1]==(in.slot==5?'0':'0'+in.slot) && matches[j]>=0){target=j;break;}
        }
        float x=(1+in.x)*576,y=(1-in.y)*360;
        if(in.click){
            if(layout->box("SM_Menu1/SM_Back").has(x,y)){open=false;return Action::Resume;}
            for(int p=0;p<10;++p){
                auto key="SM_Menu1/SM_C"+std::to_string(p+1)+(p?"":"_Checked");
                if(layout->box(key).has(x,y)) target=6*p;
            }
        }
        if(!in.usingPad && !delta && !in.slot && (in.click || in.x!=mouseX || in.y!=mouseY)){
            mouseX=in.x;mouseY=in.y;
            for(int j=offset;j<std::min(offset+6,n);++j) if(layout->card(j).has(x,y) && matches[j]>=0){
                cursor=j;
                if(in.click && layout->cards[j]=="M0001"){story=1;return Action::None;}
                if(in.click) return Action::Choose;
                target=j;
            }
        }
        for(int attempt=0;attempt<n && matches[target]<0;++attempt)
            target=(target+(delta<0?-1:1)+n)%n;
        cursor=target;offset=cursor/6*6;
        if(in.activate && layout->cards[cursor]=="M0001"){story=1;return Action::None;}
        return in.activate && matches[cursor]>=0?Action::Choose:Action::None;
    }
    if(in.slot>=1 && in.slot<=5) filter(in.slot,current);
    if(in.all) filter(0,current);
    if(in.horizontal) filter((episode+in.horizontal+6)%6,current);
    int n=int(matches.size());
    if(in.click){
        float x=(in.x+1)*576,y=(1-in.y)*360;
        if(x>=246 && x<906 && y>=154 && y<196){
            filter(int((x-246)/110),current);
            return Action::None;
        }
        if(x>=906 && x<928 && y>=209 && y<529 && n){
            cursor=std::min(n-1,int((y-209)*n/320));
            offset=std::clamp(cursor-rows/2,0,std::max(0,n-rows));
            return Action::None;
        }
        if(x>=246 && x<906 && y>=209 && y<529){
            int row=first()+int((y-209)/40);
            if(row<n){cursor=row;return Action::Choose;}
        }
        if(y>=538 && y<575 && n){
            if(x>=246 && x<366) cursor=std::max(0,first()-rows);
            if(x>=786 && x<906) cursor=std::min(n-1,first()+rows);
        }
        if(x>=246 && x<906 && y>=588 && y<634){
            if(x<466){open=false;return Action::Resume;}
            if(x<686) return Action::Restart;
            if(!in.usingPad) return Action::Quit;
        }
    }
    if(n){
        if(in.zoom){
            offset=std::clamp(offset-in.zoom,0,std::max(0,n-rows));
            cursor=std::clamp(cursor-in.zoom,offset,std::min(n-1,offset+rows-1));
        }
        if(in.page) cursor=std::clamp(cursor+in.page*rows,0,n-1);
        cursor=((cursor+in.vertical+in.cycle)%n+n)%n;
        offset=std::clamp(offset,std::max(0,cursor-rows+1),cursor);
        if(in.activate) return Action::Choose;
    }
    return Action::None;
}
}
