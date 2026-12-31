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
    float left=1e6f,top=1e6f,right=-1e6f,bottom=-1e6f;
    float k=height/30;
    for(unsigned char ch:s){
        if(ch<33 || unsigned(86+18*(ch-32))>font.size){x+=height*.45f;continue;}
        auto p=font.data+86+18*(ch-33);
        int u=half(p),v=half(p+2),ascent=half(p+4);
        // The right edge is relative to the pen, not the start of atlas ink.
        int bearing=half(p+8),w=half(p+10)+bearing;
        // FNT2 stores ascent and descent separately. Crop neither descenders nor accents.
        int h=ascent+half(p+6);
        if(textBounds && w>0 && h>0){
            left=std::min(left,x-bearing*k);right=std::max(right,x+(w-bearing)*k);
            top=std::min(top,std::round(baseline)-ascent*k);
            bottom=std::max(bottom,std::round(baseline)+(h-ascent)*k);
        }
        if(w>0 && h>0) quad(half(p+16)?extended:letters,x-bearing*k,std::round(baseline)-ascent*k,w*k,h*k,
            color,(u+.35f)/256.f,(v+.35f)/256.f,(w-.7f)/256.f,(h-.7f)/256.f);
        x+=half(p+12)*k;
    }
    if(textBounds && right>left) textBounds->push_back({left,top,right-left,bottom-top});
}
void Hud::console(bool go,bool enabled){
    // GUI.TGA: two steel end caps, a vertical display strip and four lamps.
    tile(0,600,239,120,124,68,132,93);
    tile(913,600,239,120,124,162,132,93);
    if(art["GUI.TGA"]){
        size_t first=skin.size();
        tile(238,600,676,120,4,73,93,181);
        for(size_t i=first;i<skin.size();++i){
            auto& v=skin[i];
            float x=(v.x+1)*576,y=(1-v.y)*360;
            v.u=(4.5f+(y-600)*92/120)/256;
            v.v=(74+(x-238)*179/676)/256;
        }
    }
    // Only replace the round lenses, never the steel around them.
    if(enabled && art["GUI.TGA"]) for(int j:{0,4}){
        auto r=control(j);
        float u=j==4?(hot==4?225.f:36.f):(go?102.f:162.f);
        for(int k=0;k<32;++k) for(int edge:{-1,k,k+1}){
            float a=edge*.19634954f;
            float dx=edge<0?0.f:std::cos(a),dy=edge<0?0.f:std::sin(a);
            skin.push_back({(r.x+42+36*dx)/576-1,1-(r.y+42+32*dy)/360,0,0,0,1,
                            (u+20*dx)/256,(32+20*dy)/256,0,0,1,1,1,1});
        }
    }
    chrome();
    panels.clear();
}
void Hud::draw(const std::string& level,const Mission& m,const Toolbox& box,const std::vector<Instance>& objects){
    panels.clear();letters.clear();
    auto phase=m.state();
    bool plan=phase==Phase::Planning;
    bool ru=profile && profile->russian;
    auto title=catalog.mission(level,ru);
    if(debug){
        centered({121,11,470,38},23,0x001525,title);
        centered({120,9,470,38},23,0xffffb2,title);
    }
    if(debug) text(12,127,15,white,level);
    auto goal=localized(Catalog::id(level),"goal");
    if(!goal.empty() && !debug){
        if(objective){
            quad(panels,178,8,796,92,ink,0,0,0,0,.88f);
            centered({189,10,774,25},18,gold,title+"   [F1]");
            paragraph(199,38,754,57,19,white,goal);
        }else if(plan){
            quad(panels,15,12,139,31,ink,0,0,0,0,.78f);
            centered({15,12,139,31},16,gold,ru?cp1251("F1  Задание"):"F1  Objective");
        }
    }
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
        quad(panels,18,objective?106:65,530,39,ink);
        text(32,objective?132:91,16,gold,tip);
    }
    auto& tools=m.inventory();
    planning=plan;
    if(!plan) expanded=false;
    rack=plan && !tools.empty() && (expanded || (box.selected>=0 && !objects[tools[box.selected]].visible));
    describing=plan && box.selected>=0;
    console(plan,true);
    if(plan && !rack){
        std::string tip;
        if(box.linkMode || !box.route.empty()){
            if(box.route.empty()) tip=ru?cp1251("Выбери устройство, от которого пойдёт соединение"):"Choose the source device";
            else{
                auto port=m.data().actors[box.route.front()].outputs;
                tip=catalog.message(port&Actor::Rope?"Choose next rope unit":
                    port&Actor::Belt?"Choose second belt unit":"Choose second electrical unit",ru);
            }
        }else if(box.hint==2) tip=ru?cp1251("Здесь нельзя установить устройство"):"Cannot place a device here";
        else if(box.pointed>=0){
            auto& kind=objects[box.pointed].kind;
            tip=catalog.message(kind+" desc",ru,catalog.unit(kind,ru));
        }else if(hot>=0 && hot<=7){
            const char* en[]={"Run","Previous view","Next view","Auto camera","Menu","Drag to zoom","Drag to rotate","Toolbox"};
            const char* rus[]={"Пуск","Предыдущий ракурс","Следующий ракурс","Автокамера","Меню","Потяни для приближения","Потяни для поворота","Устройства"};
            tip=ru?cp1251(rus[hot]):en[hot];
        }
        if(!tip.empty()){
            quad(panels,240,519,672,78,ink,0,0,0,0,.87f);
            paragraph(255,528,642,61,18,white,tip);
        }
    }
    if(rack){
        for(int j=box.first();j<std::min(int(tools.size()),box.first()+Toolbox::perPage);++j){
            auto r=slot(j-box.first());
            auto& item=objects[tools[j]];
            if(j==box.selected || j==box.hover) text(r.x+27,r.y+25,17,gold,"*");
            int count=0;
            for(auto id:tools) if(!objects[id].visible && objects[id].kind==item.kind) ++count;
            text(r.x+3,r.y+25,15,0x64ccff,std::to_string(j-box.first()+1));
            text(r.x+r.w-23,r.y+25,17,0xffffb2,std::to_string(count));
            centered({r.x,r.y+70,r.w,23},16,white,catalog.unit(item.kind,ru));
            if(j==box.hover){
                auto body=catalog.message(item.kind+" desc",ru,catalog.unit(item.kind,ru));
                quad(panels,260,515,632,84,0x003643,0,0,0,0,.89f);
                paragraph(275,521,602,71,18,0x83dbff,body);
            }
        }
    }
    chrome();
    if(plan && !tools.empty()) picture(expanded?"CLOSE.TGA":"TOOLBOXARROW.TGA",172,632,44,44);
    if(phase==Phase::Running || plan){
        for(int j:{1,2,3,5,6}){
            auto r=control(j);
            if(!r.w) continue;
            if(j==3){
                std::vector<Vertex> lamp;
                for(int k=0;k<24;++k){
                    for(int edge:{-1,k,k+1}){
                        float a=edge*.26179939f,radius=edge<0?0.f:15.f;
                        float x=r.x+r.w/2+radius*std::cos(a),y=r.y+r.h/2+radius*std::sin(a);
                        float light=edge<0?1.f:.35f;
                        lamp.push_back({x/576-1,1-y/360,0,0,0,1,0,0,0,0,smart?.25f:light,smart?light:.12f,.12f,1});
                    }
                }
                renderer.overlay(0,lamp);
                picture("CROSSHAIR.TGA",r.x+10,r.y+10,22,22);
                continue;
            }
            std::string key=j==1?"PREV_CAM":j==2?"NEXT_CAM":j==5?"NAV_INOUT":"NAV_PIVOT";
            if(pressed==j && assets.get("Etc.pac",(key+"_SELECTED.TGA").c_str())) key+="_SELECTED";
            else if(hot==j && assets.get("Etc.pac",(key+"_ROLL.TGA").c_str())) key+="_ROLL";
            picture(key+".TGA",r.x,r.y,r.w,r.h);
        }
    }
    if(rack){
        for(int j=box.first();j<std::min(int(tools.size()),box.first()+Toolbox::perPage);++j){
            auto r=slot(j-box.first());
            auto kind=objects[tools[j]].kind;
            auto key=kind+(m.negative(tools[j])?"_B.TGA":"_A.TGA");
            if(assets.get("Etc.pac",key.c_str())) picture(key,r.x+10,r.y+18,52,52);
            else if(scene && scene->model(kind)) miniature(*scene->model(kind),r);
        }
        if(tools.size()>Toolbox::perPage) picture("TOOLBOXARROW.TGA",898,630,36,36);
    }else if(phase==Phase::Running && smart){
        for(int n=11;n<=16;++n){
            auto kind="T00"+std::to_string(n);
            auto r=layout.box(kind);
            if(!r.w) continue;
            picture(kind+".TGA",r.x,r.y,r.w,r.h);
            if(std::none_of(objects.begin(),objects.end(),[&](auto& o){return o.visible && o.kind==kind;})){
                panels.clear();
                quad(panels,r.x,r.y,r.w,r.h,0x001823,0,0,0,0,.81f);
                chrome();
            }
        }
        auto r=layout.box("ICam");
        if(r.w) picture("LONGVIEW.TGA",r.x,r.y,r.w,r.h);
    }else if(describing){
        auto& kind=objects[tools[box.selected]].kind;
        auto body=catalog.message(kind+" desc",ru,catalog.unit(kind,ru));
        paragraph(263,629,626,67,19,0x54c5ff,body);
    }
    flush();
}
void Hud::miniature(const Model& model,Rect r){
    // Orthographic preview of the same FIN mesh and materials as the world.
    float left=1e9f,right=-1e9f,top=1e9f,bottom=-1e9f;
    auto project=[](Vertex v){
        float x=v.x,y=v.y;
        v.x=.87f*x-.5f*y;v.y=.5f*x+.87f*y-v.z*.7f;
        return v;
    };
    for(auto& entry:model.batches) for(auto v:entry.second.vertices){
        v=project(v);
        left=std::min(left,v.x);right=std::max(right,v.x);
        top=std::min(top,v.y);bottom=std::max(bottom,v.y);
    }
    float scale=50/std::max({1.f,right-left,bottom-top});
    for(auto& entry:model.batches){
        auto vertices=entry.second.vertices;
        for(auto& v:vertices){
            v=project(v);
            v.x=(r.x+r.w*.5f+(v.x-(left+right)*.5f)*scale)/576-1;
            v.y=1-(r.y+45+(v.y-(top+bottom)*.5f)*scale)/360;
            v.z=0;
        }
        renderer.overlay(entry.second.base,vertices);
    }
}
static void outline(std::vector<Vertex>&,Rect);
void Hud::contextMenu(const Toolbox& box,const Matrix& view,bool planning,float sx,float sy){
    popup={};
    if(planning && box.selected>=0){
        auto focus=box.anchor(view);
        if(std::abs(focus.x)<=1 && std::abs(focus.y)<=1){
            focus.x=std::clamp(focus.x/sx,-1.f,1.f);
            focus.y=std::clamp(focus.y/sy,-.68f,1.f);
            popup=context(focus);
        }
        if(popup.w){
            std::vector<Vertex> frame;
            auto r=popup;
            quad(frame,r.x,r.y,r.w,r.h,0x003643,0,0,0,0,.9f);
            outline(frame,r);
            renderer.overlay(0,frame);
            const char* icons[]={"ROTATECCW","ROTATECW","TOGGLE","CORDICON","DELETE"};
            for(int i=0;i<5;++i){
                std::string icon=icons[i];
                if(i==contextHit(cursorX/sx,cursorY/sy) && assets.get("Etc.pac",(icon+"_ROLL.TGA").c_str())) icon+="_ROLL";
                picture(icon+".TGA",r.x+6+i*52,r.y+11,40,40);
            }
        }
    }
}
void Hud::marker(const Toolbox& box,const Matrix& view,bool planning){
    if(pad && planning){
        float x=cursorX,y=cursorY;
        if(box.hint){
            auto p=box.cell;
            auto q=project(view,p.x,p.y,p.z);
            if(q.valid){x=q.x;y=q.y;}
        }
        picture("CURSOR_SELECT.TGA",576*(1+x)-14,360*(1-y)-14,28,28);
    }
    if(!box.hint) return;
    panels.clear();
    auto point=[&](float x,float y){
        auto& p=box.cell;
        return project(view,p.x+x,p.y+y,p.z+3);
    };
    unsigned colors[]={0,0x57ff98,red,gold,cyan};
    auto line=[&](float a,float b,float c,float d){
        auto i=point(a,b),j=point(c,d);
        if(!i.valid || !j.valid) return;
        float x=576*(1+i.x),y=360*(1-i.y),u=576*(1+j.x),v=360*(1-j.y);
        if(std::hypot(x-u,y-v)>3000) return;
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
            auto q=project(view,a.x,a.y,a.z+24);
            if(!q.valid) return;
            float u=576*(1+q.x),v=360*(1-q.y);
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
    for(unsigned char c:label) width+=c<33 || unsigned(86+18*(c-32))>font.size?13.5f:half(font.data+86+18*(c-33)+12);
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
void Hud::caption(const std::string& level){
    auto line=localized(Catalog::id(level),"adventure load");
    subtitle(line);
}
void Hud::subtitle(const std::string& line){
    if(line.empty()) return;
    panels.clear();letters.clear();
    quad(panels,132,568,888,122,ink,0,0,0,0,.85f);
    chrome();
    paragraph(154,581,844,98,22,white,line);
    flush();
}
void Hud::credits(unsigned page){
    panels.clear();letters.clear();
    std::string prefix="Page"+std::to_string(page);
    float y=110;
    for(unsigned i=1;i<=8;++i){
        for(auto field:{"Title","Names"}){
            auto key=prefix+field+std::to_string(i);
            auto line=catalog.get(key,true,catalog.get(key,false));
            if(line.empty()) continue;
            bool title=field[0]=='T';
            centered({80,y,992,42},title?25:21,title?0xffed91:0xc3faff,line);
            y+=title?44:38;
        }
    }
    flush();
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
    return catalog.message(key+" "+field,profile && profile->russian);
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
        "Resolution","Window mode","VSync","MSAA (restart)","Fog distance","Shadows","Particles","UI scale","Scene effects","Show FPS","FPS limit",
        "Master","Music","Sound effects","Video","Language","Mute music"};
    const char* ru[]={"Мёртвая зона","Стики","Мышь","Инверсия X","Инверсия Y","Пересканировать",
        "Курсор влево","Курсор вправо","Курсор вверх","Курсор вниз","Орбита влево","Орбита вправо","Наклон вверх","Наклон вниз",
        "Отдалить","Приблизить","Выбрать / поставить","Убрать","Повернуть","Соединить","Полярность","Пуск / стоп","Сброс","Следующий агент","Пауза",
        "Разрешение","Режим окна","VSync","MSAA (перезапуск)","Дальность тумана","Тени","Частицы","Масштаб интерфейса","Эффекты сцены","Показать FPS","Лимит FPS",
        "Общая","Музыка","Эффекты","Видео","Язык","Без музыки"};
    auto toggle=[&](bool on){return on?tr("ВКЛ","ON"):tr("ВЫКЛ","OFF");};
    for(int j=0;j<s.rows();++j){
        int x=36+j/13*540,y=132+j%13*32,k=j+(s.tab==0?0:s.tab==1?25:36);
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
        else if(k==34) value=toggle(p.options.v[ShowFps]);
        else if(k==35) value=p.options.fps()?std::to_string(p.options.fps()):tr("Без лимита","Unlimited");
        else if(k==36) value=std::to_string(p.volume)+"%";
        else if(k==40) value=p.russian?"RU":"EN";
        else if(k==41) value=toggle(p.mute);
        else {
            int option=k<5?Dead+k:k<33?k-25:Music+k-37;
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
void Hud::fps(unsigned rate){
    panels.clear();letters.clear();extended.clear();
    quad(panels,999,58,136,32,0x001d31,0,0,0,0,.82f);
    renderer.overlay(0,panels);
    centered({999,58,136,32},20,0xffffb2,rate?std::to_string(rate)+" FPS":"-- FPS");
    flush();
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
static void outline(std::vector<Vertex>& out,Rect r){
    for(float y:{r.y,r.y+r.h-2}) quad(out,r.x,y,r.w,2,0x3addeb);
    for(float x:{r.x,r.x+r.w-2}) quad(out,x,r.y,2,r.h,0x3addeb);
    for(int i:{-1,1}) for(int j:{-1,1}){
        float x=r.x+(i==1?r.w:0)+i*8,y=r.y+(j==1?r.h:0)+j*8;
        quad(out,x,y,-i*26,2,0x23edff);
        quad(out,x,y,2,-j*20,0x23edff);
    }
}
void Hud::panel(const Panel& panel,const std::string& level,bool silent,bool effects,const std::vector<Instance>& items){
    panels.clear();letters.clear();
    auto state=panel.screen;
    auto key=Catalog::id(level);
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
    bool ru=profile && profile->russian;
    bool won=state==Screen::Victory;
    console(true,false);
    centered({246,621,660,74},24,0x54c5ff,catalog.mission(level,ru));
    std::string group=won?"MenuRewardAdventureGroup/":"MenuAbortGroup/";
    auto bg=layout.box(group+(won?"MenuRewardPanel":"MenuAbortPanel"));
    quad(panels,bg.x,bg.y,bg.w,bg.h,0x003643,0,0,0,0,.7f);
    outline(panels,bg);
    chrome();
    auto title=won?"MenuRewardTitle":"MenuAbortTitle";
    centered(layout.box(group+title),32,0x48aaff,catalog.get(title,ru,won?"Mission complete":"Mission failed"));
    auto labels=panel.buttons(silent,effects,ru);
    for(int j=0;j<(won?3:2);++j){
        auto id=resultButton(won,j);
        centered(layout.box(group+id),31,j==panel.selected?0xffffb2:0x00ffff,catalog.get(id,ru,labels[!won && j?2:j]));
    }

    flush();
}
}
