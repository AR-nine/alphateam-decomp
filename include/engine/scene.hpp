#pragma once
#include "hal/render.hpp"
#include "engine/world.hpp"
#include <map>
#include <cmath>
#include <functional>
#include "animation.hpp"
#include <string>
namespace engine {
using hal::Matrix;
using hal::Vertex;
Matrix pose(float x=0,float y=0,float z=0,float angle=0,float ax=0,float ay=0,float az=1);
struct Instance {
    std::string kind;
    float x,y,z,angle,ax,ay,az;
    bool visible;
    Playback playback;
    explicit Instance(const Actor& actor);
    Matrix matrix() const {return pose(x,y,z,-angle,ax,ay,az);}
};
Matrix multiply(const Matrix&,const Matrix&);
Matrix camera(float x,float y,float zoom);
struct ScreenPoint {float x=0,y=0;bool valid=false;};
inline ScreenPoint project(const Matrix& m,float x,float y,float z){
    auto row=[&](int i){return m[i]*x+m[4+i]*y+m[8+i]*z+m[12+i];};
    float w=row(3);
    if(w<=0 || std::abs(row(2))>w) return {};
    return {row(0)/w,row(1)/w,true};
}
inline ScreenPoint unproject(const Matrix& m,float x,float y,float z){
    auto row=[&](int i){return m[i]-x*m[i+3];};
    auto col=[&](int i){return m[i+1]-y*m[i+3];};
    float det=row(0)*col(4)-row(4)*col(0);
    if(std::abs(det)<1e-12f) return {};
    float u=-row(12)-z*row(8),v=-col(12)-z*col(8);
    float px=(u*col(4)-v*row(4))/det,py=(v*row(0)-u*col(0))/det;
    return {px,py,project(m,px,py,z).valid};
}
struct Batch {
    Motion hazard=Motion::Rest;
    int action=-1;
    std::vector<Vertex> vertices;
    unsigned mesh=0,base=0,light=0;
};
struct Platform {
    float x,y,z,ux,uy,vx,vy,width,depth;
    bool contains(float px,float py) const {
        float dx=px-x,dy=py-y;
        float a=dx*ux+dy*uy,b=dx*vx+dy*vy;
        return a>=-width && a<=width && b>=-depth && b<=depth;
    }
};
struct Flip {
    float speed=1,offset=0,period=0;
    std::vector<std::string> names;
    // FIN stores expressions in a flip array, but the actor selects a pose.
    unsigned index(unsigned frame,Motion motion=Motion::Rest) const {
        if(names.size()==3 && names[1].find("_HAPPY.TGA")!=std::string::npos &&
           names[2].find("_PAIN.TGA")!=std::string::npos){
            switch(motion){
            case Motion::Victory:return 1;
            case Motion::Impact:case Motion::Fall:case Motion::Zap:case Motion::Water:
            case Motion::Magma:case Motion::Goo:case Motion::Foliage:case Motion::Defeat:return 2;
            default:return 0;
            }
        }
        if(names.empty() || period<=0) return 0;
        float phase=std::fmod(frame*80.f*speed+offset,period);
        if(phase<0) phase+=period;
        return std::min(unsigned(names.size()-1),unsigned(phase/period*names.size()));
    }
};
struct Model {
    std::map<std::string,Flip> flips;
    std::vector<Platform> floors;
    std::map<std::pair<std::string,std::string>,Batch> batches;
    unsigned shapes=0;
    std::function<void(Model&,Playback)> animate;
    unsigned explosionTicks=0,fallTicks=0,openingTicks=0,victoryTicks=0;
    std::map<Motion,std::string> voices;
    Playback previous;
};
Model parseModel(Bytes bytes);
class Scene {
    Resources assets;
    hal::IRenderer* renderer;
    std::map<std::string,unsigned> textures;
    std::map<std::string,Model> models;
    unsigned loadTexture(const std::string&);
public:
    Scene(Resources resources,hal::IRenderer* r):assets(resources),renderer(r){}
    void load(const std::string&);
    std::vector<Platform> platforms(const std::vector<Instance>&) const;
    unsigned frame=0;
    int hover=-1;
    void draw(const std::string&,const Matrix&,float glow=0,Playback playback={});
    const Model* model(const std::string& name) const {
        auto it=models.find(name);
        return it==models.end()?nullptr:&it->second;
    }
    size_t textureCount() const {return textures.size();}
};
}
