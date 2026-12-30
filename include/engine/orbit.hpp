#pragma once
#include "scene.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
namespace engine {
struct Vec {
    float x=0,y=0,z=0;
    Vec operator+(Vec p)const{return {x+p.x,y+p.y,z+p.z};}
    Vec operator-(Vec p)const{return {x-p.x,y-p.y,z-p.z};}
    Vec operator*(float s)const{return {x*s,y*s,z*s};}
    float dot(Vec p)const{return x*p.x+y*p.y+z*p.z;}
    Vec cross(Vec p)const{return {y*p.z-z*p.y,z*p.x-x*p.z,x*p.y-y*p.x};}
    float length()const{return std::sqrt(dot(*this));}
    Vec unit()const{return *this*(1/std::max(.00001f,length()));}
};
struct Shot {
    Vec eye,forward;
    float fov=60;
    std::string tag,binding;
};
// Interpolate the short arc even when the endpoints face opposite directions.
inline Shot flight(const Shot& a,const Shot& b,float progress){
    float t=std::clamp(progress,0.f,1.f);
    t=t*t*(3-2*t);
    auto pitch=[](Vec v){return std::atan2(v.z,std::hypot(v.x,v.y));};
    float yaw=std::atan2(a.forward.x,a.forward.y);
    yaw+=t*std::remainder(std::atan2(b.forward.x,b.forward.y)-yaw,6.2831853f);
    float p=pitch(a.forward)*(1-t)+pitch(b.forward)*t;
    return {a.eye*(1-t)+b.eye*t,{std::sin(yaw)*std::cos(p),std::cos(yaw)*std::cos(p),std::sin(p)},
            a.fov+(b.fov-a.fov)*t,{},{}};
}
struct Cameras {
    std::vector<Shot> shots;
    float nearZ=10,farZ=10000,minHeight=-1e8f,maxHeight=1e8f;
    explicit Cameras(Bytes bytes){
        if(!bytes) return;
        std::istringstream stream(std::string(reinterpret_cast<const char*>(bytes.data),bytes.size));
        std::string line;
        while(std::getline(stream,line)){
            if(!line.empty() && line.back()=='\r') line.pop_back();
            if(line.find("CAMLIMIT ")==0){
                float a,b;
                if(std::istringstream(line.substr(9))>>a>>b && a<b){minHeight=a;maxHeight=b;}
            }
            if(line.find("NEARFAR ")==0){
                float a,b;
                if(std::istringstream(line.substr(8))>>a>>b && a>0 && b>a) {nearZ=a;farZ=b;}
            }
            if(line.find("Camera;")!=0) continue;
            std::istringstream row(line);
            std::string field;
            auto take=[&](){field.clear();std::getline(row,field,';');return field;};
            take();Shot shot;shot.binding=take();
            float n[8]{};
            bool valid=true;
            for(float& v:n) if(!(std::istringstream(take())>>v) || !std::isfinite(v)) valid=false;
            if(!valid || n[7]<10 || n[7]>150) continue;
            shot.eye={n[0],n[1],n[2]};shot.fov=n[7];
            auto m=pose(0,0,0,-n[3],n[4],n[5],n[6]);
            shot.forward={m[4],m[5],m[6]};
            while(row && !take().empty()){
                auto key=take(),value=take();
                if(key=="Intelligent") shot.tag=value;
                else if(key.find("_CAM")!=key.npos) shot.tag=key;
                else if(key=="Target" || key=="Actor") shot.binding=value;
            }
            if(shot.tag=="ABORT") shot.tag="ABORT_CAM";
            if(shot.tag=="x") shot.tag="Intelligent";
            shots.push_back(shot);
        }
    }
};
inline Matrix perspective(Vec eye,Vec direction,float degrees,float n,float f){
    auto d=direction.unit();
    auto r=d.cross({0,0,1});
    r=r.length()<.0001f?Vec{1,0,0}:r.unit();
    auto u=r.cross(d);
    float s=1/std::tan(degrees*.00872664626f),a=(f+n)/(f-n);
    Matrix v{r.x,u.x,d.x,0,r.y,u.y,d.y,0,r.z,u.z,d.z,0,-r.dot(eye),-u.dot(eye),-d.dot(eye),1};
    return multiply({s,0,0,0, 0,s*1.6f,0,0, 0,0,a,1, 0,0,-2*n*f/(f-n),0},v);
}
// Pointer capture belongs to the control pressed, even outside its rectangle.
struct CameraDrag {
    int button=-1,pressed=-1;
    unsigned feedback=0;
    static int direction(int hit){return hit==1?-1:hit==2?1:0;}
    void update(hal::Input& in,int hit){
        if(in.click) button=(direction(hit) || hit==5 || hit==6)?hit:-1;
        if(in.click && direction(hit)) in.preset=direction(hit);
        if(in.preset){
            feedback=9;pressed=in.preset<0?1:2;
        }else if(feedback) --feedback;
        if(!feedback) pressed=in.leftHeld?button:-1;
        if(button==5) in.dolly+=in.dragY*530;
        if(button==6){in.lookX+=in.dragX*1.65f;in.lookY+=in.dragY*1.25f;}
        if(!in.leftHeld) button=-1;
    }
};
struct Orbit {
    Cameras cameras;
    float yaw=0,pitch=.92f,zoom=1,targetYaw=0,targetPitch=.92f,targetZoom=1,vx=0,vy=0;
    float left=1e9f,right=-1e9f,bottom=1e9f,top=-1e9f,floorZ=0;
    Vec lower{-1e8f,-1e8f,-1e8f},upper{1e8f,1e8f,1e8f};
    Vec bounded(Vec v)const{
        return {std::clamp(v.x,lower.x,upper.x),std::clamp(v.y,lower.y,upper.y),std::clamp(v.z,lower.z,upper.z)};
    }
    float baseYaw=0,basePitch=.92f,radius=650,fov=60;
    Vec center,focus;
    int agent=0;
    bool tracking=false,running=false;
    std::vector<unsigned> agents;
    struct Triangle{
        Vec p,a,b;
        Vec low{std::min({p.x,p.x+a.x,p.x+b.x}),std::min({p.y,p.y+a.y,p.y+b.y}),std::min({p.z,p.z+a.z,p.z+b.z})};
        Vec high{std::max({p.x,p.x+a.x,p.x+b.x}),std::max({p.y,p.y+a.y,p.y+b.y}),std::max({p.z,p.z+a.z,p.z+b.z})};
        Vec closest(Vec q) const {
            Vec n=a.cross(b);
            Vec d=q-p;
            float area=n.dot(n),u=d.cross(b).dot(n),v=a.cross(d).dot(n);
            if(area>1e-8f && u>=0 && v>=0 && u+v<=area) return p+(a*u+b*v)*(1/area);
            auto edge=[&](Vec start,Vec e){
                return start+e*std::clamp((q-start).dot(e)/std::max(1e-9f,e.dot(e)),0.f,1.f);
            };
            auto best=edge(p,a);
            for(auto pt:{edge(p,b),edge(p+a,b-a)})
                if((pt-q).dot(pt-q)<(best-q).dot(best-q)) best=pt;
            return best;
        }
    };
    std::vector<Triangle> shell;
    // Sweep a sphere enclosing the near plane. Each closest point gives
    // a supporting plane and a conservative advance, including at seams.
    float clearance() const {
        float k=std::tan(std::max(75.f,fov)*.00872664626f);
        return cameras.nearZ*std::sqrt(1+1.391f*k*k)+1;
    }
    Vec sweep(Vec start,Vec end) const {
        Vec ray=end-start;
        float limit=ray.length(),r=clearance();
        if(limit<.0001f) return start;
        Vec dir=ray.unit();
        Vec lo{std::min(start.x,end.x)-r,std::min(start.y,end.y)-r,std::min(start.z,end.z)-r};
        Vec hi{std::max(start.x,end.x)+r,std::max(start.y,end.y)+r,std::max(start.z,end.z)+r};
        for(const auto& tri:shell){
            if(tri.high.x<lo.x || tri.low.x>hi.x || tri.high.y<lo.y || tri.low.y>hi.y ||
               tri.high.z<lo.z || tri.low.z>hi.z) continue;
            float t=0;
            for(int i=0;i<12 && t<limit;++i){
                auto at=start+dir*t;
                auto delta=at-tri.closest(at);
                float dist=delta.length(),speed=-dir.dot(delta)/std::max(.0001f,dist);
                if(speed<=.00001f) break; // Allow backing out of a tight mount.
                if(dist<=r+.001f || i==11){limit=t;break;}
                t+=(dist-r)/speed;
            }
        }
        return limit>=ray.length()?end:start+dir*limit;
    }
    bool clearFlight(Vec a,Vec b) const {
        return (sweep(a,b)-b).length()<.01f && clearPath(a,b);
    }
    Vec forward() const {
        float c=std::cos(pitch);
        return {std::sin(yaw)*c,std::cos(yaw)*c,-std::sin(pitch)};
    }
    // Sweep the focus-to-eye segment against the actual transformed FIN triangles.
    Vec safe(Vec from,Vec to,bool travel=false) const {
        auto ray=to-from;
        float limit=ray.length();
        auto d=ray.unit();
        for(auto& t:shell){
            auto h=d.cross(t.b);
            float det=t.a.dot(h);
            if(std::abs(det)<.0001f) continue;
            auto offset=from-t.p;
            float u=offset.dot(h)/det;
            if(u<0 || u>1) continue;
            auto q=offset.cross(t.a);
            float v=d.dot(q)/det;
            if(v<0 || u+v>1) continue;
            float hit=t.b.dot(q)/det;
            if(travel){
                if(hit>.01f && hit<limit-.01f) return from;
                continue;
            }
            if(hit>cameras.nearZ+2 && hit<limit+clearance()) limit=std::min(limit,std::max(cameras.nearZ+1,hit-clearance()));
        }
        return from+d*limit;
    }
    bool clearPath(Vec a,Vec b) const {
        return (safe(a,b,true)-b).length()<.01f;
    }
    std::vector<unsigned> presets;
    int current=0,initial=0;
    unsigned transition=0;
    Vec previousEye;
    float previousYaw=0,previousPitch=0,previousFov=0;
    bool fixed=false;
    Vec position;
    float distance=0;
    Vec constrained;
    bool constrainedView=false,authoredStart=false;
    Vec eye()const{
        if(fixed) return position;
        if(constrainedView) return constrained;
        auto desired=focus-forward()*(radius/zoom);
        // A floor-height pivot may be inside a platform. The PUZ mount
        // is the starting point for collision, never that virtual pivot.
        return authoredStart && !tracking?desired:safe(focus,desired);
    }
    void setView(Vec origin,Vec dir,float angle){
        fixed=true;tracking=false;vx=vy=0;
        position=origin;
        yaw=targetYaw=std::atan2(dir.x,dir.y);
        pitch=targetPitch=std::asin(std::clamp(-dir.unit().z,-1.f,1.f));
        fov=angle;
        distance=dir.z<-.1f?std::clamp((floorZ-origin.z)/dir.z,80.f,2000.f):400.f;
        focus=position+forward()*distance;
    }
    void change(int direction){
        if(presets.empty()) return;
        previousEye=eye();previousYaw=yaw;previousPitch=pitch;previousFov=fov;
        int n=int(presets.size());
        current=(current+direction%n+n)%n;
        auto& s=cameras.shots[presets[current]];
        setView(s.eye,s.forward,s.fov);
        // Cut instead of travelling through a wall between camera mounts.
        transition=clearFlight(previousEye,s.eye)?16:0;
    }
    void slide(Vec offset){
        position=sweep(position,bounded(position+offset));
    }
    Matrix view()const{
        if(!transition) return perspective(eye(),forward(),fov,cameras.nearZ,cameras.farZ);
        float t=1-transition/16.f;
        t=t*t*(3-2*t);
        float a=previousYaw+std::remainder(yaw-previousYaw,6.2831853f)*t;
        float b=previousPitch+(pitch-previousPitch)*t;
        Vec dir{std::sin(a)*std::cos(b),std::cos(a)*std::cos(b),-std::sin(b)};
        return perspective(previousEye*(1-t)+eye()*t,dir,previousFov+(fov-previousFov)*t,cameras.nearZ,cameras.farZ);
    }
    Orbit(const World& world,const std::vector<Instance>& list,const std::vector<Platform>& floors={},const Scene* scene=nullptr)
        :cameras(world.source){
        auto include=[&](float x,float y){
            left=std::min(left,x);right=std::max(right,x);
            bottom=std::min(bottom,y);top=std::max(top,y);
        };
        for(auto& p:floors){
            float dx=std::abs(p.ux)*p.width+std::abs(p.vx)*p.depth;
            float dy=std::abs(p.uy)*p.width+std::abs(p.vy)*p.depth;
            include(p.x-dx,p.y-dy);include(p.x+dx,p.y+dy);
        }
        for(unsigned i=0;i<list.size();++i){
            auto& o=list[i];
            if(!o.visible || o.kind.empty()) continue;
            if(scene && (o.kind[0]=='E' || o.kind.rfind("OG",0)==0)){
                if(auto model=scene->model(o.kind)){
                    auto m=o.matrix();
                    auto point=[&](Vertex p){return Vec{m[0]*p.x+m[4]*p.y+m[8]*p.z+m[12],
                        m[1]*p.x+m[5]*p.y+m[9]*p.z+m[13],m[2]*p.x+m[6]*p.y+m[10]*p.z+m[14]};};
                    for(auto& entry:model->batches){
                        auto& verts=entry.second.vertices;
                        for(size_t j=2;j<verts.size();j+=3){
                            auto a=point(verts[j-2]);
                            shell.push_back({a,point(verts[j-1])-a,point(verts[j])-a});
                        }
                    }
                }
            }
            if(o.kind[0]=='E' || o.kind[0]=='B') continue;
            include(o.x,o.y);
            if(o.kind.size()==5 && o.kind.find("T001")==0){
                if(world.actors[i].solver) agents.insert(agents.begin(),i);
                else agents.push_back(i);
            }
        }
        if(left>right) left=right=bottom=top=0;
        floorZ=!agents.empty()?list[agents.front()].z:floors.empty()?0:floors.front().z;
        center={(left+right)/2,(bottom+top)/2,floorZ+12};
        radius=std::clamp(std::max(right-left,top-bottom)*.85f,320.f,1250.f);
        for(unsigned i=0;i<cameras.shots.size();++i)
            if(cameras.shots[i].tag.empty()) presets.push_back(i);
        for(auto& s:cameras.shots){
            if(!s.tag.empty() || s.forward.z>-.55f || s.eye.z<center.z+100) continue;
            float dist=(center.z-s.eye.z)/s.forward.z;
            auto p=s.eye+s.forward*dist;
            if(p.x<left || p.x>right || p.y<bottom || p.y>top) continue;
            center=p;radius=dist;fov=s.fov;authoredStart=true;
            for(unsigned i=0;i<presets.size();++i)
                if(&s==&cameras.shots[presets[i]]) current=int(i);
            baseYaw=std::atan2(s.forward.x,s.forward.y);
            basePitch=std::asin(-s.forward.z);
            break;
        }
        initial=current;
        focus=center;yaw=targetYaw=baseYaw;pitch=targetPitch=basePitch;
        if(!shell.empty() && !presets.empty()){
            // Open seams in the decorative shell must not permit unlimited travel.
            float pad=std::clamp(radius*.45f,150.f,480.f);
            lower={left-pad,bottom-pad,cameras.minHeight};
            upper={right+pad,top+pad,std::min(cameras.maxHeight,floorZ+radius+pad)};
            auto includeView=[&](Vec p){
                lower={std::min(lower.x,p.x),std::min(lower.y,p.y),std::min(lower.z,p.z)};
                upper={std::max(upper.x,p.x),std::max(upper.y,p.y),std::max(upper.z,p.z)};
            };
            includeView(eye());
            for(auto i:presets) includeView(cameras.shots[i].eye);
        }
    }
    void step(const hal::Input& in,const std::vector<Instance>& list,bool run){
        auto before=eye();
        if(transition) --transition;
        if(in.zoom || in.lookX || in.lookY || in.orbit || in.tilt || in.dolly || in.centerView ||
           in.turn || in.held || in.panX || in.panY || in.dx || in.dy) transition=0;
        if(run!=running || in.home || (run && in.cycle)){
            transition=0;
            current=initial;
            tracking=run && !agents.empty();running=run;
            if(tracking && in.cycle) agent=(agent+in.cycle+int(agents.size()))%int(agents.size());
            fixed=false;
            constrainedView=false;
            if(!tracking){
                targetYaw=baseYaw;targetPitch=basePitch;focus=center;
                if(!shell.empty()){
                    yaw=baseYaw;pitch=basePitch;zoom=1;
                    if(!presets.empty()) fov=cameras.shots[presets[initial]].fov;
                    before=eye();
                }
            }
            targetZoom=tracking?1.6f:1;vx=vy=0;
        }
        if(in.preset) change(in.preset);
        if(in.centerView){
            auto p=unproject(view(),in.x,in.y,floorZ);
            if(p.valid){
                auto origin=eye();
                Vec point{std::clamp(p.x,left,right),std::clamp(p.y,bottom,top),floorZ};
                auto dir=point-origin;
                if(dir.length()>cameras.nearZ){
                    setView(origin,dir.unit(),fov);
                    distance=dir.length();focus=point;
                }
            }
        }
        if(!fixed && (in.lookX || in.lookY || in.dolly)) setView(eye(),forward(),fov);
        if(fixed && !in.home){
            yaw+=in.lookX;
            if(in.lookY) pitch=std::clamp(pitch-in.lookY,-1.54f,1.54f);
            if(in.orbit || in.tilt || in.turn || in.held){
                yaw+=in.orbit+.035f*(in.held?in.held:in.turn);
                pitch=std::clamp(pitch+in.tilt,-1.54f,1.54f);
                position=sweep(position,bounded(focus-forward()*distance));
            }
            targetYaw=yaw;targetPitch=pitch;
            Vec side{std::cos(yaw),-std::sin(yaw),0};
            Vec up=side.cross(forward());
            slide(forward()*(in.dolly+in.zoom*48.f)-side*(in.dx*7+in.panX*distance*.58f)
                -up*(in.dy*7+in.panY*distance*.36f));
            focus=position+forward()*distance;
            return;
        }
        if(in.dx || in.dy || in.panX || in.panY) tracking=false;
        targetYaw+=in.orbit+.035f*(in.held?in.held:in.turn);
        targetPitch=std::clamp(targetPitch+in.tilt,.32f,1.42f);
        yaw+=std::remainder(targetYaw-yaw,6.2831853f)*.18f;
        pitch+=(targetPitch-pitch)*.18f;
        targetZoom=std::clamp(targetZoom*std::exp(.18f*in.zoom),.55f,4.f);
        auto anchor=unproject(view(),in.x,in.y,focus.z);
        constrainedView=false;
        zoom+=(targetZoom-zoom)*.2f;
        if(!tracking && in.zoom && anchor.valid){
            auto next=unproject(view(),in.x,in.y,focus.z);
            if(next.valid){focus.x+=anchor.x-next.x;focus.y+=anchor.y-next.y;}
        }
        vx+=(in.dx*.018f-vx)*.2f;vy+=(in.dy*.025f-vy)*.2f;
        float scale=radius/zoom*std::tan(fov*.00872664626f);
        float a=(vx+in.panX)*scale,b=(vy+in.panY)*scale/(1.6f*std::sin(pitch));
        focus.x-=a*std::cos(yaw)+b*std::sin(yaw);
        focus.y+=a*std::sin(yaw)-b*std::cos(yaw);
        if(tracking){
            auto& o=list[agents[agent]];
            focus=focus*.87f+Vec{o.x,o.y,o.z+30}*.13f;
        }
        focus.x=std::clamp(focus.x,left,right);focus.y=std::clamp(focus.y,bottom,top);
        if(!shell.empty() && !in.home && !tracking){
            auto desired=bounded(eye());
            constrained=sweep(before,desired);
            constrainedView=true;
            // Do not accumulate invisible pan motion on the other side of a wall.
            auto correction=constrained-desired;
            focus.x=std::clamp(focus.x+correction.x,left,right);
            focus.y=std::clamp(focus.y+correction.y,bottom,top);
        }
    }
};
}
