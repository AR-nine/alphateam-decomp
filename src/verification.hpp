#pragma once
#include <cstdlib>
#include <sstream>

// Opt-in desktop integration run. Keep generated files in a separate cwd.
struct Verification {
    bool enabled=false,returned=false;
    std::vector<engine::Rect> bounds;
    int hqStep=0,frames=0,plans=0;
    bool started=false;
    static bool sample(const std::string& id){
        return id=="M1010.PUZ" || id=="M2010.PUZ" || id=="M3010.PUZ" ||
               id=="M4010.PUZ" || id=="M4070.PUZ";
    }
    void shot(hal::Host& host,std::string key){
        float z=host.depthCoverage(.00001f,.999999f);
        std::printf("capture %s depth=%.6f\n",key.c_str(),z);
        for(auto r:bounds) std::printf("ink %s %.2f %.2f %.2f %.2f\n",key.c_str(),r.x,r.y,r.w,r.h);
        host.capture((key+".bmp").c_str());
    }
    void prepare(engine::Mission& m,engine::Resources& res,const std::vector<engine::Instance>& list,
                 unsigned training,std::string id){
        if(training){
            const char* routes[]={"","","U0045 U0188","U0175 U0204","U0078 U0074 U0027"};
            std::istringstream path(routes[training]);
            std::vector<unsigned> ids;
            for(std::string k;path>>k;) for(unsigned i=0;i<list.size();++i) if(list[i].kind==k) ids.push_back(i);
            if(training>1 && !m.connect(ids)) throw std::runtime_error("Training link rejected");
        }else{
            auto plan=std::make_unique<engine::World>();
            if(!plan->parse(res.get("Etc.pac",(id.substr(0,5)+"_SOLVED.PUZ").c_str())))
                throw std::runtime_error("Missing campaign layout");
            m.apply(*plan);
        }
    }
    void input(hal::DisplayFit fit,hal::Input& in,engine::Screen screen,bool menu,engine::Hud& hud,
               engine::Headquarters& hq,engine::Scene& scene,const std::vector<engine::Instance>& list){
        using engine::Screen;
        if(in.quit) throw std::runtime_error("Interrupted verification");
        in={};
        if(++frames>2500) throw std::runtime_error("Route timeout");
        if(menu){in.menu=true;return;}
        if(screen==Screen::Settings){
            switch(hqStep++){
            case 1:in.usingPad=true;in.pad.pressed=1<<hal::LB;break;
            case 2:case 3:in.click=true;in.x=-.5f;in.y=1-276.f/360;break;
            default:in.menu=true;
            }
        }else if(screen==Screen::Headquarters && !returned){
            if(frames<14) return;
            if(frames==14){in.x=-.49f;in.y=-.1f;return;}
            int action=hqStep==0?2:hqStep==5?1:0;
            ++hqStep;
            for(int y=40;y<720;y+=24) for(int x=32;x<1152;x+=24){
                if((x<270 && y<190) || hud.layout.home(x,y)>=0) continue;
                in.x=x/576.f-1;in.y=1-y/360.f;
                if(hq.pick(scene,list,in.x*fit.x/fit.lens,in.y*fit.y)==action){
                    in.click=true;
                    std::printf("HQ mesh click %d at %d %d\n",action,x,y);return;
                }
            }
            std::printf("HQ label click %d\n",action);
            auto r=hud.layout.box(std::string("MenuHQGroup/")+engine::Layout::hq(action));
            in.x=(r.x+r.w/2)/576-1;in.y=1-(r.y+r.h/2)/360;in.click=true;
        }else if(screen==Screen::Brief && frames>=2){
            in.click=true;in.x=390.f/576-1;in.y=1-520.f/360;
        }else if(screen==Screen::Failure) throw std::runtime_error("Failed mission");
        else if(screen==Screen::Victory) in.activate=true;
    }
};
