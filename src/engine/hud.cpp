#include "engine/hud.hpp"
#include <algorithm>
#include <string_view>
#include <cmath>
#include <stdexcept>
namespace engine {
namespace {
constexpr unsigned ink=0x10141a,white=0xf4f8fc,muted=0xa8c2d6,cyan=0x55e6ff,gold=0xffce18,red=0xff735d;
void quad(std::vector<Vertex>& list,float x,float y,float w,float h,unsigned rgb,
          float u=0,float v=0,float du=0,float dv=0,float alpha=1){
    for(int corner:{0,1,3,3,2,0}){
        int i=corner&1,j=corner>>1;
        list.push_back({(x+i*w)/576-1,1-(y+j*h)/360,0,0,0,1,u+i*du,v+j*dv,0,0,
            (rgb>>16)/255.f,((rgb>>8)&255)/255.f,(rgb&255)/255.f,alpha});
    }
}
int half(const uint8_t* p){return int16_t(p[0]|(p[1]<<8));}
std::string label(const std::string& kind,bool ru){
    static const std::map<std::string,std::string> names={
        {"U0179","ARROW"},{"U0177","JUMP"},{"U0023","SPRING"},{"U0164","STAIRS"},
        {"U0181","BELT"},{"U0198","LASER"},{"U0200","MIRROR"},{"U0132","V MIRROR"},
        {"U0016","TOWER"},{"U0033","SLIDE"},{"U0045","POWER"},{"U0071","MOTOR"},
        {"U0074","PULLEY"},{"U0078","WINCH"},{"U0026","PUNCH"},{"U0184","TURBO"},
        {"U0197A","BOMB"},{"U0197B","REMOTE"},{"U0206","SEESAW"},{"U0027","SEESAW"},
        {"U0038","CANNON"},{"U0201","EJECT"},{"U0188","LIFT"},{"U0004","DIVE"},
        {"U0017","CATAPULT"},{"U0022","LAUNCH"},{"U0057","NUDGE"},{"U0067","MOTOR"},
        {"U0157","DYNAMO"},{"U0166","L POWER"},{"U0175","MOTOR"},{"U0186","PUNCH"},
        {"U0204","LASER"},{"U0165","HANGER"}};
    if(ru){
        static const std::map<std::string,std::string> russian={
            {"U0179",u8"СТРЕЛКА"},{"U0177",u8"ПРЫЖОК"},{"U0023",u8"БАТУТ"},{"U0164",u8"ЛЕСТНИЦА"},
            {"U0181",u8"ЛЕНТА"},{"U0198",u8"ЛАЗЕР"},{"U0200",u8"ЗЕРКАЛО"},{"U0132",u8"ЗЕРКАЛО В"},
            {"U0016",u8"БАШНЯ"},{"U0033",u8"ГОРКА"},{"U0045",u8"ПИТАНИЕ"},{"U0071",u8"МОТОР"},
            {"U0074",u8"БЛОК"},{"U0078",u8"ЛЕБЕДКА"},{"U0026",u8"УДАР"},{"U0184",u8"ТУРБО"},
            {"U0197A",u8"БОМБА"},{"U0197B",u8"ПУЛЬТ"},{"U0206",u8"КАЧЕЛИ"},{"U0027",u8"КАЧЕЛИ"},
            {"U0038",u8"ПУШКА"},{"U0201",u8"ЗАПУСК"},{"U0188",u8"ЛИФТ"},{"U0004",u8"НЫРОК"},
            {"U0017",u8"КАТАПУЛЬТА"},{"U0022",u8"ПУСК"},{"U0057",u8"ТОЛЧОК"},{"U0067",u8"МОТОР"},
            {"U0157",u8"ДИНАМО"},{"U0166",u8"ДАТЧИК"},{"U0175",u8"МОТОР"},{"U0186",u8"УДАР"},
            {"U0204",u8"ЛАЗЕР"},{"U0165",u8"ПОДВЕС"}};
        auto localized=russian.find(kind);
        if(localized!=russian.end()) return cp1251(localized->second);
    }
    auto it=names.find(kind);
    return it==names.end()?kind:it->second;
}
}
Hud::Hud(Resources assets,hal::IRenderer& r):renderer(r),font(assets.get("Etc.pac","EUROSTILE BOLD.DDF")),assets(assets),layout(assets.get("Etc.pac","UILAYOUT.TXT")),catalog(assets){
    if(font.size<86+94*18 || !hal::equal({font.data,4},"FNT2") || half(font.data+72)!=33)
        throw std::runtime_error("Missing Eurostile FNT2 metrics");
    auto image=hal::decodeTga(assets.get("Etc.pac","EUROSTILE BOLD_0.TGA"),-1);
    if(image.width!=256 || image.height!=256) throw std::runtime_error("Unexpected glyph atlas");
    atlas=r.texture(image);
    auto gui=assets.get("Etc.pac","GUI.TGA");
    if(gui) art["GUI.TGA"]=r.texture(hal::decodeTga(gui));
    auto page=assets.get("Etc.pac","EUROSTILE BOLD_1.TGA");
    second=page?r.texture(hal::decodeTga(page,-1)):atlas;

}
// GUI.TGA has a horizontal row of four lamps and a vertical steel rail.
// Inset the UVs to avoid sampling adjacent sprites with linear filtering.
void Hud::tile(float x,float y,float w,float h,float u,float v,float a,float b){
    if(art["GUI.TGA"]) quad(skin,x,y,w,h,white,(u+.5f)/256,(v+.5f)/256,(a-1)/256,(b-1)/256);
}
void Hud::plate(float x,float y,float w,float h,bool active){
    if(art["GUI.TGA"]){
        // Stretch the unmarked steel strips, preserving the bevels.
        tile(x,y,w,h,4,75,18,175);
        tile(x+4,y+3,w-8,h-6,24,76,7,170);
        if(active) tile(x+1,y+1,5,h-2,13,74,4,172);
        return;
    }
    quad(panels,x,y,w,h,0x08090b);
    quad(panels,x+1,y+1,w-3,h-3,active?0xffef94:0x98a3a8);
    quad(panels,x+3,y+3,w-6,h-6,active?gold:0x303840);
    quad(panels,x+3,y+h/2,w-6,h/2-3,active?0xf8b308:0x1b2027);
    quad(panels,x+4,y+h-4,w-8,1,active?0xad6802:0x46505b);
    for(float u:{x+2,x+w-5}) quad(panels,u,y+2,3,3,ink);
}
void Hud::chrome(){
    renderer.overlay(0,panels);
    if(!skin.empty()) renderer.overlay(art.at("GUI.TGA"),skin);
    skin.clear();
}
void Hud::text(float x,float baseline,float height,unsigned color,const std::string& s){
    float k=height/30;
    for(unsigned char ch:s){
        if(ch<33 || unsigned(86+18*(ch-32))>font.size){x+=height*.45f;continue;}
        auto p=font.data+86+18*(ch-33);
        int u=half(p),v=half(p+2),ascent=half(p+4);
        // The right edge is relative to the pen, not the start of atlas ink.
        int bearing=half(p+8),w=half(p+10)+bearing;
        // FNT2 stores ascent and descent separately. Crop neither descenders nor accents.
        int h=ascent+half(p+6);
        if(w>0 && h>0) quad(half(p+16)?extended:letters,x-bearing*k,std::round(baseline)-ascent*k,w*k,h*k,
            color,(u+.35f)/256.f,(v+.35f)/256.f,(w-.7f)/256.f,(h-.7f)/256.f);
        x+=half(p+12)*k;
    }
}
void Hud::draw(const std::string& level,const Mission& m,const Toolbox& box,const std::vector<Instance>& objects){
    panels.clear();letters.clear();
    auto phase=m.state();
    bool plan=phase==Phase::Planning;
    unsigned accent=phase==Phase::Blocked?red:plan?gold:cyan;
    bool ru=profile && profile->russian;
    const char* localizedStates[]={u8"ПЛАН",u8"ЗАПУСК",u8"ПРОВАЛ",u8"ПОБЕДА"};
    const char* states[]={"PLANNING","RUNNING","FAILED","COMPLETE"};
    if(art["GUI.TGA"]){
        tile(0,0,1152,48,24,76,7,170);
        tile(0,614,1152,34,24,76,7,170);
        chrome();
    }else quad(panels,0,0,1152,48,ink,0,0,0,0,.96f);
    quad(panels,0,46,1152,2,accent);
    paragraph(12,12,146,32,18,white,catalog.mission(level,ru));
    if(debug) text(12,127,15,white,level);
    const char* enButtons[]={plan?"START  Space":"STOP  Space","RESET  R","NEXT AGENT","CAMERA  F","MENU  Esc"};
    const char* ruButtons[]={plan?"ПУСК  Space":"СТОП  Space","СБРОС  R","СЛЕД. АГЕНТ","КАМЕРА  F","МЕНЮ  Esc"};
    if(pad){
        enButtons[0]=plan?"START":"STOP";ruButtons[0]=plan?"ПУСК":"СТОП";
        enButtons[1]=plan?"RESET":"B  RESET";ruButtons[1]=plan?"СБРОС":"B  СБРОС";
        enButtons[2]="RB  NEXT";ruButtons[2]="RB  ДАЛЕЕ";
        enButtons[3]="RS  CAMERA";ruButtons[3]="RS  КАМЕРА";
        enButtons[4]="BACK";ruButtons[4]="BACK";
    }
    for(int i=0;i<5;++i){
        float x=166+160*i;
        bool disabled=i==2 && plan;
        plate(x,5,154,38,hot==i);
        if(!i) tile(x+3,7,34,34,plan?69:131,1,62,62);
        text(x+40,30,14,disabled?muted:hot==i?gold:white,ru?cp1251(ruButtons[i]):enButtons[i]);
    }
    quad(panels,980,10,156,27,accent);
    text(1001,30,15,ink,ru?cp1251(localizedStates[unsigned(phase)]):states[unsigned(phase)]);
    if(m.data().training){
        const char* en[]={"","Space: follow all four floor arrows","L: power switch, then lift","L: motor, then laser","L: winch, pulley, then seesaw"};
        const char* rus[]={"",u8"Пробел: пройди четыре стрелки",u8"L: выключатель, затем подъёмник",u8"L: мотор, затем лазер",u8"L: лебёдка, блок, затем качели"};
        auto id=m.data().training;
        std::string tip=ru?cp1251(rus[id]):en[id];
        if(!plan) tip=ru?cp1251(u8"Наблюдай за агентом"):"Watch the agent";
        else if(id>1 && m.lessonReady()) tip=ru?cp1251(u8"Связь готова. Нажми пробел"):"Connected. Press Space";
        else if(!box.route.empty()) tip+="  ["+std::to_string(box.route.size())+"]";
        if(pad && plan){
            if(id==1 || m.lessonReady()) tip=ru?cp1251("START   Запустить"):"START   Run";
            else if(tip.size()>1) tip[0]='Y';
        }
        quad(panels,18,65,530,39,ink);
        text(32,91,16,gold,tip);
    }
    auto& tools=m.inventory();
    if(!art["GUI.TGA"]) quad(panels,0,614,1152,34,ink);
    quad(panels,0,614,1152,2,gold);
    float rack=std::max(1,std::min(9,int(tools.size())-box.first()))*128.f;
    quad(panels,0,648,tools.empty()?350:rack,72,ink);
    tile(0,646,6,74,4,74,17,178);
    text(16,637,14,cyan,(ru?cp1251(u8"ГАДЖЕТЫ   "):"TOOLBOX   ")+std::to_string(tools.size()));
    if(tools.size()>Toolbox::perPage && plan) text(145,636,12,gold,ru?cp1251(u8"ДАЛЬШЕ"):"NEXT");
    if(box.invalid) text(214,637,13,red,ru?cp1251(u8"ВЫБЕРИТЕ ДРУГУЮ ПОЗИЦИЮ ИЛИ РАЗЪЕМ"):"INVALID TARGET   /   TRY ANOTHER POSITION OR PORT");
    else if(plan && pad){
        const unsigned colors[]={0x78da54,0xff6347,0x44baff,0xffca20};
        const char* en[]={"PLACE","BACK","TURN","LINK / FLIP"};
        const char* rus[]={"ВЫБОР","НАЗАД","ПОВОРОТ","СВЯЗЬ / СМЕНА"};
        for(int i=0;i<4;++i){
            float x=226+i*134;
            for(int row=-10;row<=10;++row){
                float half=std::sqrt(float(110-row*row));
                quad(panels,x-half,630+row,2*half,1,colors[i]);
            }
            text(x-5,635,14,ink,std::string(1,"ABXY"[i]));
            text(x+16,635,12,white,ru?cp1251(rus[i]):en[i]);
        }
        text(808,636,14,gold,ru?cp1251("LB / RB   ГАДЖЕТЫ"):"LB / RB   TOOLBOX");
    }
    else if(!box.route.empty()) text(214,637,13,gold,ru?cp1251(u8"L   ДОБАВИТЬ БЛОК ИЛИ КОНЕЦ      C   ОТМЕНА"):"L   ADD PULLEY OR ENDPOINT      C   CANCEL");
    else if(plan) text(210,637,13,white,ru?cp1251("TAB  ВЫБОР    G  СТАВИТЬ    T  ПОВОРОТ    ПКМ  УБРАТЬ"):"TAB  SELECT    G  PLACE    T  TURN    RMB  STORE");
    if(plan && !pad){
        for(int i=0;i<3;++i){
            float x=808+112*i;
            plate(x,617,108,28,box.linkMode && !i);
            text(x+9,637,13,box.linkMode && !i?gold:white,ru?cp1251(i==0?"L  СВЯЗЬ":i==1?"P  СМЕНА":"C  ОТМЕНА"):(i==0?"L  LINK":i==1?"P  FLIP":"C  CANCEL"));
        }
    } else if(!plan && pad) text(214,637,14,white,ru?cp1251("LB / RB    АГЕНТ     START    СТОП"):"LB / RB    AGENT     START    STOP");
    else if(!plan) text(214,637,13,muted,ru?cp1251("TAB   СЛЕДУЮЩИЙ АГЕНТ"):"TAB   NEXT AGENT");
    for(int i=box.first();i<std::min(int(tools.size()),box.first()+Toolbox::perPage);++i){
        auto& item=objects[tools[i]];
        float x=128*(i-box.first())+5;
        bool chosen=i==box.selected;
        plate(x,648,118,65,chosen);
        quad(panels,x+5,651,108,3,chosen?white:item.visible?cyan:muted);
        int count=0;
        for(auto id:tools) if(!objects[id].visible && objects[id].kind==item.kind) ++count;
        auto color=chosen?gold:white;
        paragraph(x+7,655,106,25,12,color,catalog.unit(item.kind,ru));
        text(x+7,702,15,color,std::to_string(i-box.first()+1));
        text(x+78,702,14,color,"x"+std::to_string(count));
        auto k=label(item.kind,false);
        bool jump=k=="JUMP" || k=="SPRING" || k=="LIFT" || k=="LAUNCH" || k=="EJECT" || k=="CATAPULT";
        bool beam=k=="LASER" || k=="CANNON";
        bool mirror=k.find("MIRROR")!=k.npos;
        // Draw each symbol using the same virtual pixels as the hit zones.
        unsigned tint=chosen?gold:cyan;
        if(!assets.get("Etc.pac",(item.kind+(m.negative(tools[i])?"_B.TGA":"_A.TGA")).c_str())) for(int j=-10;j<=10;++j){
            float u=x+48,v=695;
            if(mirror) quad(panels,u+j,v-j,3,3,tint);
            else if(beam) quad(panels,u+j,v,3,3,chosen?ink:red);
            else if(k=="PULLEY" || k=="MOTOR" || k=="WINCH"){
                for(int sign:{-1,1}) quad(panels,u+j,v+sign*std::sqrt(float(100-j*j)),3,3,tint);
            } else {
                quad(panels,u+(jump?0:j),v+(jump?j:0),3,3,tint);
                if(j>2) for(int sign:{-1,1})
                    quad(panels,u+(jump?sign*(10-j):j),v+(jump?-j:sign*(10-j)),3,3,tint);
            }
        }
        if(m.negative(tools[i])) text(x+102,700,12,color,"-");
        if(i==box.hover){
            auto tip=[&](const char* a,const char* b){return ru?cp1251(a):std::string(b);};
            auto desc=jump?tip("Подбрасывает агента","Launch an agent"):
                beam?tip("Стреляет по направлению установки","Fire along the selected axis"):
                mirror?tip("Перенаправляет луч","Redirect a beam"):
                k=="ARROW"?tip("Меняет направление агента","Redirect an agent"):
                k=="PULLEY" || k=="WINCH"?tip("Передаёт усилие троса","Transmit rope tension"):
                k=="MOTOR" || k=="POWER" || k=="DYNAMO"?tip("Питает механизм","Power a device"):
                k=="BOMB"?tip("Разрушает преграды","Destroy obstacles"):
                tip("Выберите и укажите место на поле","Select and place on the board");
            float left=std::min(x,642.f);
            quad(panels,left,557,504,48,ink);
            text(left+12,587,16,white,catalog.unit(item.kind,ru)+"   /   "+desc);
        }
    }
    if(tools.empty()) text(16,690,15,muted,ru?cp1251(u8"НЕТ ПЕРЕНОСНЫХ ГАДЖЕТОВ"):"NO MOVABLE GADGETS");
    chrome();
    const char* icons[]={"","ROTATECCW","NEXT_CAM","ICAM","MENU"};
    for(int i=1;i<5;++i){
        std::string key=icons[i];
        if(hot==i && assets.get("Etc.pac",(key+"_ROLL.TGA").c_str())) key+="_ROLL";
        picture(key+".TGA",173+i*160,10,28,28);
    }
    for(int i=box.first();i<std::min(int(tools.size()),box.first()+Toolbox::perPage);++i){
        auto key=objects[tools[i]].kind+(m.negative(tools[i])?"_B.TGA":"_A.TGA");
        if(assets.get("Etc.pac",key.c_str())) picture(key,40+128*(i-box.first()),680,30,30);
    }
    flush();
}
void Hud::marker(const Toolbox& box,const Matrix& view,bool planning){
    if(pad && planning){
        float x=cursorX,y=cursorY;
        if(box.hint){
            auto p=box.cell;
            x=view[0]*p.x+view[4]*p.y+view[12];
            y=view[1]*p.x+view[5]*p.y+view[9]*p.z+view[13];
        }
        picture("CURSOR_SELECT.TGA",576*(1+x)-14,360*(1-y)-14,28,28);
    }
    if(!box.hint) return;
    panels.clear();
    auto point=[&](float x,float y){
        auto& p=box.cell;
        float u=view[0]*(p.x+x)+view[4]*(p.y+y)+view[12];
        float v=view[1]*(p.x+x)+view[5]*(p.y+y)+view[9]*(p.z+3)+view[13];
        return std::pair<float,float>{576*(1+u),360*(1-v)};
    };
    unsigned colors[]={0,0x57ff98,red,gold,cyan};
    auto line=[&](float a,float b,float c,float d){
        auto [x,y]=point(a,b);auto [u,v]=point(c,d);
        int n=int(std::hypot(x-u,y-v))+1;
        for(int i=0;i<=n;++i) quad(panels,x+(u-x)*i/n-1,y+(v-y)*i/n-1,3,3,colors[box.hint]);
    };
    for(float side:{-32.f,32.f}){line(side,-32,side,32);line(-32,side,32,side);}
    if(box.hint!=4){
        float x=-std::sin(box.angle),y=-std::cos(box.angle);
        line(-16*x,-16*y,23*x,23*y);
        for(float side:{-11.f,11.f}) line(23*x,23*y,9*x+y*side,9*y-x*side);
    }
    renderer.overlay(0,panels);
}
void Hud::wires(const Mission& m,const Toolbox& box,const std::vector<Instance>& objects,const Matrix& view){
    panels.clear();
    const auto& w=m.data();
    auto route=[&](const unsigned* ids,unsigned count,unsigned color){
        float x=0,y=0;
        for(unsigned i=0;i<count;++i) if(!objects[ids[i]].visible) return;
        for(unsigned i=0;i<count;++i){
            const auto& a=objects[ids[i]];
            auto project=[&](int row){return view[row]*a.x+view[row+4]*a.y+view[row+8]*(a.z+24)+view[row+12];};
            float u=576*(1+project(0)),v=360*(1-project(1));
            if(i){
                float dist=std::min(2000.f,std::hypot(u-x,v-y));
                for(float j=0;j<dist;j+=6) quad(panels,x+(u-x)*j/dist,y+(v-y)*j/dist,3,3,color);
            }
            quad(panels,u-3,v-3,7,7,color);x=u;y=v;
        }
    };
    for(unsigned i=0;i<w.linkCount;++i){
        auto& link=w.links[i];
        route(link.path,link.size,link.progress==link.size?0x72ff8b:link.rope?gold:link.belt?0xf68e64:cyan);
    }
    route(box.route.data(),unsigned(box.route.size()),white);
    if(!panels.empty()) renderer.overlay(0,panels);
}
void Hud::centered(Rect r,float size,unsigned color,const std::string& label){
    float width=0;
    for(unsigned char c:label) width+=c<33?13.5f:half(font.data+86+18*(c-33)+12);
    float scale=std::min(size/30.f,(r.w-6)/std::max(1.f,width));
    if(scale>0) text(r.x+(r.w-width*scale)/2,r.y+r.h/2+scale*10,scale*30,color,label);
}
void Hud::cue(hal::IAudio& audio,const std::string& key){
    auto it=layout.sounds.find(key);
    if(it!=layout.sounds.end()){
        auto name=it->second;
        for(char& c:name) if(c>='a' && c<='z') c-=32;
        auto sound=assets.get("Audio.pac",name.c_str());
        if(sound) audio.play(sound);
    }
}
void Hud::menu(const Menu& m,bool){
    panels.clear();letters.clear();
    bool ru=profile && profile->russian;
    if(m.story){
        auto num=std::string(m.story<10?"0":"")+std::to_string(m.story);
        auto group="BriefingPage"+num;
        auto r=layout.box(group+"/BriefingPanel");
        quad(panels,r.x,r.y,r.w,r.h,0x003643,0,0,0,0,.85f);chrome();
        auto block=layout.box(group+"/BriefingTitle"+num);
        paragraph(block.x,block.y,block.w,block.h,21,0x62caff,catalog.get("BriefingTitle"+num,ru,catalog.get("BriefingTitle"+num,true)));
        for(auto& id:layout.groups[group]){
            auto a=layout.box(group+"/"+id);
            if(id=="BriefingQuit") picture("CLOSE.TGA",a.x,a.y,a.w,a.h);
            else if(id=="BriefingBack") picture("NEXT.TGA",a.x,a.y,a.w,a.h);
            else if(id=="BriefingNext") picture("NEXT.TGA",a.x+a.w,a.y+a.h,-a.w,-a.h);
            else if(layout.images.count(id)) picture(layout.images[id],a.x,a.y,a.w,a.h);
        }
        flush();return;
    }
    auto bg=layout.box("SM_Menu1/SM_Panel");
    quad(panels,bg.x,bg.y,bg.w,bg.h,0x003643,0,0,0,0,.7f);
    centered(layout.box("SM_Menu1/SM_Title"),30,0x54c5ff,catalog.get("SM_Title",ru,"Single Missions"));
    for(int j=m.first();j<std::min(m.first()+6,int(m.matches.size()));++j){
        if(m.matches[j]<0) continue;
        auto r=layout.card(j);
        if(j==m.cursor) quad(panels,r.x-3,r.y-3,r.w+6,r.h+6,0xffffb2);
    }
    chrome();
    for(int j=m.first();j<std::min(m.first()+6,int(m.matches.size()));++j){
        if(m.matches[j]<0) continue;
        auto r=layout.card(j);
        auto& name=m.levels[m.matches[j]];
        bool story=layout.cards[j]=="M0001";
        picture(story?"BRIEF.TGA":Catalog::id(name)+".TGA",r.x,r.y,r.w,r.h);
        if(profile && profile->stars.count(name)) picture("CHECKON.TGA",r.x+3,r.y+3,32,32);
        r.y+=r.h-29;r.h=29;
        panels.clear();quad(panels,r.x,r.y,r.w,r.h,0x001d31,0,0,0,0,.87f);chrome();
        centered(r,17,j==m.cursor?0xffffb2:0x00ffff,catalog.mission(story?"M0001":name,ru));
    }
    for(int i=0;i<10;++i){
        auto r=layout.box("SM_Menu1/SM_C"+std::to_string(i+1)+(i?"":"_Checked"));
        picture(i==m.first()/6?"CHECKON.TGA":"PAGE.TGA",r.x,r.y,r.w,r.h);
    }
    auto back=layout.box("SM_Menu1/SM_Back");
    picture("CLOSE.TGA",back.x,back.y,back.w,back.h);
    if(m.choice()>=0){
        auto& name=m.levels[m.choice()];
        bool extra=layout.cards[m.cursor]=="M0001" || name=="CREDITS.PUZ";
        centered({170,532,812,45},24,0xffffb2,extra?catalog.mission(layout.cards[m.cursor]=="M0001"?"M0001":name,ru):
            catalog.episode(name[1]-48,ru)+"   /   "+catalog.mission(name,ru));
    }
    flush();
}
void Hud::flush(){
    renderer.overlay(atlas,letters);
    renderer.overlay(second,extended);
    extended.clear();
}
std::string Hud::localized(std::string key,const std::string& field){
    return catalog.get(key+" "+field,profile && profile->russian);
}
void Hud::picture(std::string key,float x,float y,float w,float h){
    auto& texture=art[key];
    if(!texture){
        auto data=assets.get("Etc.pac",key.c_str());
        if(!data && key.size()==9 && key.front()=='M') data=assets.get("Etc.pac","BRIEF_TEAM2.TGA");
        if(!data) return;
        texture=renderer.texture(hal::decodeTga(data));
    }
    std::vector<Vertex> rect;
    quad(rect,x,y,w,h,0xffffff,0,0,1,1);
    renderer.overlay(texture,rect);
}
void Hud::settings(const Settings& s,const hal::Host& host){
    using namespace hal;
    const auto& p=*profile;
    auto tr=[&](const char* ru,const char* en){return p.russian?cp1251(ru):std::string(en);};
    panels.clear();letters.clear();
    quad(panels,0,0,1152,720,ink,0,0,0,0,.94f);
    text(42,48,28,gold,tr("РАСШИРЕННЫЕ НАСТРОЙКИ","ADVANCED SETTINGS"));
    std::string tabs[]={tr("1   УПРАВЛЕНИЕ","1   CONTROLS"),tr("2   ГРАФИКА","2   VIDEO"),tr("3   ЗВУК","3   AUDIO")};
    for(int j=0;j<3;++j){
        plate(36+j*360,70,354,50,j==s.tab);
        text(56+j*360,103,22,j==s.tab?gold:white,tabs[j]);
    }
    const char* en[]={"Deadzone","Stick speed","Mouse speed","Invert X","Invert Y","Scan devices",
        "Cursor left","Cursor right","Cursor up","Cursor down","Orbit left","Orbit right","Tilt up","Tilt down",
        "Zoom out","Zoom in","Select / place","Remove","Rotate","Link","Polarity","Start / stop","Reset","Next agent","Pause",
        "Resolution","Window mode","VSync","MSAA (restart)","Fog distance","Shadows","Particles","UI scale","Scene effects",
        "Master","Music","Sound effects","Video","Language","Mute music"};
    const char* ru[]={"Мёртвая зона","Стики","Мышь","Инверсия X","Инверсия Y","Пересканировать",
        "Курсор влево","Курсор вправо","Курсор вверх","Курсор вниз","Орбита влево","Орбита вправо","Наклон вверх","Наклон вниз",
        "Отдалить","Приблизить","Выбрать / поставить","Убрать","Повернуть","Соединить","Полярность","Пуск / стоп","Сброс","Следующий агент","Пауза",
        "Разрешение","Режим окна","VSync","MSAA (перезапуск)","Дальность тумана","Тени","Частицы","Масштаб интерфейса","Эффекты сцены",
        "Общая","Музыка","Эффекты","Видео","Язык","Без музыки"};
    auto toggle=[&](bool on){return on?tr("ВКЛ","ON"):tr("ВЫКЛ","OFF");};
    for(int j=0;j<s.rows();++j){
        int x=36+j/13*540,y=132+j%13*32,k=j+(s.tab==0?0:s.tab==1?25:34);
        if(j==s.row) plate(x,y,532,32,true);
        text(x+14,y+22,18,j==s.row?gold:white,tr(ru[k],en[k]));
        std::string value;
        if(k==5) value=">>";
        else if(k>=6 && k<25){
            int b=p.options.bindings[k-6];
            const char* buttons[]={"A","B","X","Y","Back","Start","LB","RB","LS","RS","Up","Down","Left","Right"};
            const char* axes[]={"LX","LY","RX","RY","LT","RT"};
            if(s.capture && j==s.row) value=tr("Нажмите...","Press...");
            else if(!b) value=tr("Стандарт","Default");
            else if(b<512) value=host.keyName(b);
            else if(b<550) value=std::string("Pad ")+buttons[b-520];
            else value=std::string(axes[(b-550)/2])+(b%2?"+":"-");
        }else if(k==33) value=toggle(p.effects);
        else if(k==34) value=std::to_string(p.volume)+"%";
        else if(k==38) value=p.russian?"RU":"EN";
        else if(k==39) value=toggle(p.mute);
        else {
            int option=k<5?Dead+k:k<33?k-25:Music+k-35;
            int v=p.options.v[option];
            if(option==Resolution) value=std::to_string(Options::widths[v])+" x "+std::to_string(Options::heights[v]);
            else if(option==Mode) value=v==0?tr("Оконный","Window"):v==1?tr("Без рамки","Borderless"):tr("Полный экран","Fullscreen");
            else if(option==Msaa) value=v?std::to_string(1<<v)+"x":"-";
            else value=Options::high[option]==1?toggle(v):std::to_string(v)+"%";
        }
        text(x+324,y+22,17,cyan,value);
    }
    if(!s.tab){
        auto& devices=host.devices();
        plate(36,565,1074,84);
        if(devices.empty()) text(55,615,20,gold,tr("Нет контроллеров","No controllers"));
        else {
            unsigned n=s.device%devices.size();
            auto& d=devices[n];
            auto& a=d.state;
            std::string names;
            for(unsigned j=0;j<devices.size();++j) names+=(j==n?" > ":"   ")+devices[j].name.substr(0,32);
            paragraph(48,568,1040,34,17,gold,names);
            auto val=[](float v){return std::to_string(int(100*v));};
            text(58,632,18,white,"LX "+val(a.lx)+"     LY "+val(a.ly)+"     RX "+val(a.rx)+"     RY "+val(a.ry)+
                "     LT "+val(a.lt)+"     RT "+val(a.rt)+"     BUTTONS "+std::to_string(a.down));
        }
    }
    plate(888,658,220,48);
    text(930,689,19,gold,tr("ESC   НАЗАД","ESC   BACK"));
    text(42,688,17,white,s.capture?tr("Клавиша, кнопка или ось    Esc отменить","Key, button or axis    Esc cancel"):
        tr("ЛКМ / ПКМ   Изменить     ПКМ   Снять назначение     LB / RB   Вкладки","Left / right click   Adjust     Right click   Unbind     LB / RB   Tabs"));
    chrome();flush();
}
void Hud::fade(float opacity){
    panels.clear();
    quad(panels,0,0,1152,720,0,0,0,0,0,std::clamp(opacity,0.f,1.f));
    renderer.overlay(0,panels);
}
void Hud::paragraph(float x,float y,float width,float height,float size,unsigned color,std::string body){
    for(char& ch:body) if(ch=='\n' || ch=='\r') ch=' ';
    std::vector<std::string> lines;
    while(!body.empty()){
        lines.clear();
        for(size_t start=0;start<body.size();){
            float used=0;
            size_t end=start,space=start;
            for(;end<body.size();++end){
                unsigned char c=body[end];
                if(c==' ') space=end;
                used+=c<33 || unsigned(86+18*(c-32))>font.size?size*.45f:half(font.data+86+18*(c-33)+12)*size/30;
                if(used>width) break;
            }
            if(end<body.size() && space>start) end=space;
            end=std::max(start+1,end);
            lines.push_back(body.substr(start,end-start));
            start=end;
            while(start<body.size() && body[start]==' ') ++start;
        }
        if(lines.size()*size*1.32f<=height || size<=1) break;
        size-=.5f;
    }
    for(auto& row:lines){text(x,y+size,size,color,row);y+=size*1.32f;}
}
void Hud::panel(const Panel& panel,const std::string& level,bool silent,bool effects,const std::vector<Instance>& items){
    panels.clear();letters.clear();
    auto state=panel.screen;
    bool home=state==Screen::Headquarters || state==Screen::Settings;
    auto key=Catalog::id(level);
    unsigned accent=state==Screen::Failure?red:gold;
    if(state==Screen::Headquarters){
        bool russian=profile && profile->russian;
        auto captions=panel.buttons(silent,effects,russian);
        auto bg=layout.box("MenuHQGroup/MenuPanel");
        quad(panels,bg.x,bg.y,bg.w,bg.h,0x003643,0,0,0,0,.70f);
        chrome();
        picture("ALPHA TEAM.TGA",16,8,180,180);
        picture("LEGO LOGO.TGA",202,30,64,64);
        if(profile) text(939,39,18,gold,(russian?cp1251("ЗВЁЗДЫ  "):"STARS  ")+std::to_string(profile->stars.size())+" / 51");
        for(int j=0;j<4;++j){
            auto key=Layout::hq(j);
            bool on=j==panel.selected;
            centered(layout.box(std::string("MenuHQGroup/")+key),on?39:36,on?0xffffb2:0x00ffff,catalog.get(key,russian,captions[j]));
        }
        flush();return;
    }
    if(state==Screen::Brief){
        bool ru=profile && profile->russian;
        auto bg=layout.box("BriefingPage01/BriefingPanel");
        quad(panels,bg.x,bg.y,bg.w,bg.h,0x003643,0,0,0,0,.85f);
        chrome();
        centered({305,52,542,37},25,0x50c4ff,catalog.episode(key[1]-48,ru));
        centered({305,90,542,46},34,0x00ffff,catalog.mission(level,ru));
        picture(key+".TGA",321,151,188,188);
        int count=0;
        for(auto& obj:items) if(obj.kind.find("T001")==0 && count<6){
            float x=525+110*(count%3),y=148+102*(count/3);
            picture(obj.kind+".TGA",x+14,y,77,77);
            centered({x,y+77,105,22},16,0xffffb2,catalog.unit(obj.kind,ru));++count;
        }
        auto story=localized(key,"adventure load");
        paragraph(320,353,510,134,20,white,story+" "+localized(key,"goal"));
        auto labels=panel.buttons(silent,effects,ru);
        for(int j=0;j<3;++j) centered({307.f+180*j,499,174,45},22,j==panel.selected?0xffffb2:0x00ffff,labels[j]);
        flush();return;
    }
    quad(panels,0,0,1152,720,0x020916,0,0,0,0,home?.14f:.74f);
    tile(0,0,481,720,24,76,7,170);
    tile(453,0,29,720,4,74,18,178);
    quad(panels,445,0,8,720,gold);
    for(int y=0;y<720;y+=24) for(int i=0;i<8;++i) quad(panels,445+i,y+i,1,12,ink);
    quad(panels,66,316,350,2,0x254557);
    auto title=state==Screen::Headquarters?"HEADQUARTERS":state==Screen::Settings?"SETTINGS":
        state==Screen::Brief?"MISSION BRIEFING":state==Screen::Victory?"MISSION COMPLETE":"MISSION FAILED";
    bool ru=profile && profile->russian;
    auto heading=ru?cp1251(state==Screen::Headquarters?u8"ШТАБ":state==Screen::Settings?u8"НАСТРОЙКИ":
        state==Screen::Brief?u8"БРИФИНГ":state==Screen::Victory?u8"МИССИЯ ВЫПОЛНЕНА":u8"МИССИЯ ПРОВАЛЕНА"):title;
    text(66,300,21,accent,heading);
    auto labels=panel.buttons(silent,effects,ru,profile?profile->volume:75);
    if(profile && home){
        auto score=std::to_string(profile->stars.size());
        text(66,343,14,cyan,(ru?cp1251(u8"ЗВЁЗДЫ   "):"STARS   ")+score+" / 51");
        text(245,343,13,muted,ru?cp1251(silent?u8"M  МУЗЫКА ВЫКЛ":u8"M  МУЗЫКА ВКЛ"):(silent?"M  MUSIC OFF":"M  MUSIC ON"));
    }
    for(int i=0;i<int(labels.size());++i){
        bool on=panel.selected==i;
        float y=365+66*i;
        plate(66,y,350,54,on);
        tile(70,y+4,46,46,on?193:7,1,61,61);
        quad(panels,66,y,4,54,on?white:0x2c6574);
        paragraph(122,y+13,245,31,18,on?gold:white,labels[i]);
        text(374,y+35,18,on?gold:cyan,">");
    }
    if(pad) text(66,682,14,gold,ru?cp1251("A   ПРИНЯТЬ      B   НАЗАД"):"A   CONFIRM      B   BACK");
    else text(66,682,13,muted,ru?cp1251(u8"СТРЕЛКИ   ВЫБОР     ENTER   ПРИНЯТЬ"):"UP / DOWN    SELECT      ENTER    CONFIRM");
    if(!home){
        plate(536,92,562,536);
        quad(panels,536,92,562,5,gold);
        tile(536,97,18,531,4,74,18,178);
        tile(1080,97,18,531,82,74,15,178);
        text(568,143,18,cyan,catalog.episode(key[1]-48,ru));
        paragraph(568,152,500,64,22,white,catalog.mission(level,ru));
        if(state==Screen::Brief) paragraph(782,224,290,188,16,muted,localized(key,"adventure load"));
        paragraph(568,432,498,178,18,white,localized(key,"goal"));
    }
    chrome();
    picture("ALPHA TEAM.TGA",77,19,232,232);
    picture("LEGO LOGO.TGA",332,87,84,84);
    if(!home){
        picture(key+".TGA",568,222,190,190);
        int i=0;
        bool story=state==Screen::Brief && !localized(key,"adventure load").empty();
        if(!story) for(auto& o:items) if(o.kind.find("T001")==0 && i<6){
            picture(o.kind+".TGA",796+(i%3)*91,222+(i/3)*94,84,84);
            ++i;
        }
        if(!i && !story) picture("BRIEF_TEAM2.TGA",808,222,190,190);
    }
    flush();
}
}
