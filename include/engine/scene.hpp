#pragma once
#include "hal/render.hpp"
#include "engine/world.hpp"
#include <map>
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
struct Batch {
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
struct Model {
    std::vector<Platform> floors;
    std::map<std::pair<std::string,std::string>,Batch> batches;
    unsigned shapes=0;
    std::function<void(Model&,Playback)> animate;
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
    int hover=-1;
    void draw(const std::string&,const Matrix&,float glow=0,Playback playback={});
    const Model* model(const std::string& name) const {
        auto it=models.find(name);
        return it==models.end()?nullptr:&it->second;
    }
    size_t textureCount() const {return textures.size();}
};
}
