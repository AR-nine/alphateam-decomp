#pragma once
#include "orbit.hpp"
#include "mission.hpp"
namespace engine {
struct Director {
    bool automatic=true,active=false,wide=false,chase=false;
    unsigned elapsed=0,intro=0,delay=0,agentId=0,closeStart=0;
    Phase last=Phase::Planning;
    Matrix shot{};
    Vec follow,stage,facing,lastEye,lastDirection;
    float lastFov=60;
    bool staged=false;
    Shot anchor;
    unsigned flightTick=18;
    int mount=-1;
    bool introClear=false;
    bool ready()const{return delay && elapsed>=delay;}
    void update(Orbit& orbit,const Mission& mission,const std::vector<Instance>& list,
                const Scene& scene,bool skipIntro,const hal::Input& in){
        auto phase=mission.state();
        bool changed=last!=phase;
        if(changed){wide=chase=false;elapsed=delay=0;last=phase;intro=180;}
        ++elapsed;
        const bool continuing=active;
        const int previousMount=mount;
        mount=-1;
        active=staged=false;
        if(!automatic){
            delay=phase==Phase::Blocked?mission.failureDelay():1;
            return;
        }
        if(orbit.agents.empty()){delay=1;return;}
        agentId=orbit.agents[orbit.agent];
        if(phase==Phase::Blocked && mission.fallen()<list.size()) agentId=mission.fallen();
        else if(phase==Phase::Blocked && mission.shocked()<list.size()) agentId=mission.shocked();
        else if(phase==Phase::Blocked && mission.collided()<list.size()) agentId=mission.collided();
        auto& agent=list[agentId];
        Vec target{agent.x,agent.y,agent.z+32};
        auto& bank=orbit.cameras;
        auto set=[&](Vec eye,Vec direction,float fov){
            if(direction.length()<.01f){
                eye=orbit.eye();direction=orbit.forward();fov=orbit.fov;
            }
            lastEye=eye;lastDirection=direction.unit();lastFov=fov;
            shot=perspective(eye,direction,fov,bank.nearZ,bank.farZ);
            active=true;
        };
        auto choose=[&](const char* tag,Vec subject,bool aim){
            const Shot* best=nullptr;
            float score=1e10f;
            for(auto& s:bank.shots) if(s.tag==tag){
                float d=(subject-s.eye).length();
                if(d<=bank.nearZ || d>=bank.farZ) continue;
                if(aim && !orbit.clearPath(s.eye,subject)) continue;
                // Retain the current mount near a bisector to avoid frame-to-frame switching.
                float rank=d*((&s-bank.shots.data())==previousMount?.8f:1.f);
                if(rank<score){best=&s;score=rank;}
            }
            if(best){
                mount=int(best-bank.shots.data());
                if(!continuing || previousMount!=mount){
                    anchor={lastEye,lastDirection,lastFov,{},{}};
                    flightTick=continuing && phase!=Phase::Blocked && orbit.clearFlight(lastEye,best->eye)?0:18;
                }
                Shot goal{best->eye,aim?(subject-best->eye).unit():best->forward,best->fov,{},{}};
                if(flightTick<18) goal=flight(anchor,goal,++flightTick/18.f);
                set(goal.eye,goal.forward,goal.fov);
            }
            return best!=nullptr;
        };
        if(phase==Phase::Planning){
            if(skipIntro || in.lookX || in.lookY || in.dolly || in.preset || in.centerView || in.click || in.zoom || in.orbit || in.tilt || in.held || in.turn ||
               in.dx || in.dy || in.panX || in.panY || in.home || in.slot) intro=180;
            if(++intro<110 && !bank.shots.empty()){
                auto& first=bank.shots.front();
                if(first.tag.empty() && first.forward.z>-.55f){
                    float t=std::clamp((intro-55.f)/55.f,0.f,1.f);
                    if(intro==1) introClear=orbit.clearFlight(first.eye,orbit.eye());
                    if(!introClear && t>0) return;
                    auto view=flight(first,{orbit.eye(),orbit.forward(),orbit.fov,{},{}},t);
                    set(view.eye,view.forward,view.fov);
                }
            }
            return;
        }
        if(phase==Phase::Blocked){
            delay=mission.failureDelay();
            if(mission.fallen()<list.size()){
                auto falling=mission.displayed(agentId);
                // Look along the gap so the near lip cannot hide the splash.
                auto [dx,dy]=mission.fallDirection();
                Vec lip{agent.x+42*dx,agent.y+42*dy,agent.z+30};
                Vec eye=orbit.safe(lip,lip+Vec{-130*dy,130*dx,178});
                target={falling.x,falling.y,std::max(agent.z-125,falling.z+32)};
                if((eye-lip).length()>bank.nearZ+60 && dx*dx+dy*dy>.5f){
                    set(eye,target-eye,49);
                    return;
                }
            }
            if(!choose("ABORT_CAM",target,true)) choose("TEEVEE_CAM",target,false);
            return;
        }
        auto id=mission.doorIndex();
        bool door=id<list.size() && mission.data().actors[id].active;
        Vec exit{};
        unsigned age=0;
        if(door){
            auto& a=mission.data().actors[id];
            exit={float(a.x),float(a.y),float(a.z+75)};
            age=a.age;
        }
        if(phase==Phase::Complete){
            auto m=scene.model(agent.kind);
            unsigned length=m && m->victoryTicks?m->victoryTicks:120;
            if(changed){
                auto gate=door?scene.model(list[id].kind):nullptr;
                unsigned opening=gate?gate->openingTicks:0;
                closeStart=opening>age?opening-age:0;
                delay=closeStart+length+75;
            }
            // Frame the celebration on the approach tile, clear of the
            // threshold where the simulation has already retired the walker.
            if(door){
                float best=320;
                for(auto& button:list) if(button.kind=="OG0019B" && button.visible){
                    Vec start{button.x,button.y,button.z};
                    if((start-exit).length()>400) continue;
                    for(auto& o:list) if(o.kind=="U0179" && o.visible){
                        Vec pos{o.x,o.y,o.z};
                        float dist=(pos-start).length();
                        if(dist>=best || std::abs(pos.z-start.z)>10 || dist<30) continue;
                        best=dist;stage=pos;facing=(pos-start).unit();staged=true;
                    }
                }
                if(staged) target=stage+Vec{0,0,32};
            }
            if((elapsed<closeStart || elapsed>closeStart+length) && door && choose("DOOR_CAM",exit,true)) return;
            // Remote locks often finish with the solver inside a laser
            // emitter. Stage the close-up on a nearby supported vector.
            if(!staged && door){
                float nearest=1e9f;
                for(auto& tile:list){
                    if(!tile.visible || tile.kind!="U0179" || !mission.hasFloor(tile.x,tile.y,tile.z)) continue;
                    Vec pos{tile.x,tile.y,tile.z};
                    float d=(pos-target).length();
                    if(d>=nearest) continue;
                    stage=pos;nearest=d;staged=true;
                }
                if(staged){target=stage+Vec{0,0,32};facing=poseDirection(agent);}
            }
            if(choose("REWARD_CAM",target,true) && (lastEye-target).length()<320) return;
            Vec look=staged?facing:poseDirection(agent);
            Vec eye=orbit.safe(target,target+look*126+Vec{0,0,38});
            // Test the sightline against dynamic props as well as the shell.
            float best=-1e9f;
            for(int j=0;j<8;++j){
                float a=j*.78539816f;
                Vec dir{look.x*std::cos(a)-look.y*std::sin(a),look.y*std::cos(a)+look.x*std::sin(a),0};
                auto candidate=orbit.safe(target,target+dir*126+Vec{0,0,38});
                auto ray=candidate-target;
                float score=ray.length()+12*std::cos(a);
                for(auto& o:list){
                    if(!o.visible || &o==&agent || o.kind.empty() || o.kind[0]=='E' || o.kind=="U0179") continue;
                    Vec delta=Vec{o.x,o.y,o.z+32}-target;
                    float t=std::clamp(delta.dot(ray)/std::max(1.f,ray.dot(ray)),0.f,1.f);
                    if((delta-ray*t).length()<46) score-=200;
                }
                if(score>best){best=score;eye=candidate;if(staged) facing=dir;}
            }
            set(eye,target-eye,52);
            return;
        }
        if(in.cycle){wide=false;chase=true;}
        if(wide){
            Vec p=orbit.center;
            Vec eye=orbit.safe(p,p-orbit.forward()*orbit.radius);
            set(eye,p-eye,75);
            return;
        }
        if(chase){
            auto d=poseDirection(agent);
            Vec eye=orbit.safe(target,target-d*145+Vec{0,0,65});
            set(eye,target+d*65-eye,65);
            return;
        }
        if(door && age<100 && choose("DOOR_CAM",exit,true)) return;
        if(changed || in.cycle || (follow-target).length()>350) follow=target;
        follow=follow*.83f+target*.17f;
        if(agent.kind=="T0001" && choose("TEEVEE_CAM",follow,true)) return;
        if(agent.playback.motion==Motion::Press && choose("fixed_pan",follow,true)) return;
        if(choose("Intelligent",follow,true)) return;
        Vec eye=orbit.safe(follow,follow-orbit.forward()*std::clamp(orbit.radius/orbit.zoom,185.f,345.f));
        Vec aim=follow;
        // Keep a nearby detonation in the automatic shot as the rider jumps off.
        for(auto& burst:mission.explosions()){
            if(!burst.primary) continue;
            float age=float(mission.data().ticks-burst.tick);
            Vec origin{burst.x,burst.y,burst.z};
            if(age>=36 || (origin-follow).length()>330) continue;
            aim=follow+(origin-follow)*(.48f*std::min(1.f,(36-age)/18));
            break;
        }
        set(eye,aim-eye,orbit.fov);
    }
    static Vec poseDirection(const Instance& a){
        auto m=a.matrix();
        return {-m[4],-m[5],0};
    }
};
}
