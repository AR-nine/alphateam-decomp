#pragma once
#include "scene.hpp"
#include <sstream>
#include <cmath>
namespace engine {
struct Headquarters {
    float eye[3]{137,-180,38},rotation=.838f,axis[3]{-.05f,-.02f,-.998f},fov=70;
    float offset=0;
    explicit Headquarters(Bytes puz){
        std::string s(reinterpret_cast<const char*>(puz.data),puz.size);
        auto first=s.find("Camera;;");
        if(first==s.npos) return;
        std::istringstream row(s.substr(first+8));
        char sep;
        row>>eye[0]>>sep>>eye[1]>>sep>>eye[2]>>sep>>rotation>>sep>>axis[0]>>sep>>axis[1]>>sep>>axis[2]>>sep>>fov;
    }
    Matrix view() const {
        auto m=multiply(pose(0,0,0,rotation+offset,axis[0],axis[1],axis[2]),pose(-eye[0],-eye[1],-eye[2]));
        float scale=.625f/std::tan(fov*.008726646f);
        return multiply({scale,0,0,0,0,0,1.001f,1,0,scale*1.6f,0,0,0,0,-4,0},m);
    }
    // Screen-space barycentrics with interpolated NDC depth. Occluding
    // triangles participate even when they do not have an action.
    int pick(const Scene& scene,const std::vector<Instance>& objects,float x,float y) const {
        float best=1;
        int action=-1;
        for(auto& obj:objects){
            auto model=scene.model(obj.kind);
            if(!model || !obj.visible) continue;
            auto m=multiply(view(),obj.matrix());
            for(auto& [key,b]:model->batches){
                if(key.first=="STARFIELD.TGA") continue;
                auto& v=b.vertices;
                for(size_t i=0;i+2<v.size();i+=3){
                    float a[3],c[3],z[3];
                    bool behind=false;
                    for(int j=0;j<3;++j){
                        auto& p=v[i+j];
                        auto row=[&](int k){return m[k]*p.x+m[k+4]*p.y+m[k+8]*p.z+m[k+12];};
                        float w=row(3);
                        if(w<=0){behind=true;break;}
                        a[j]=row(0)/w-x;c[j]=row(1)/w-y;z[j]=row(2)/w;
                    }
                    if(behind) continue;
                    float u=a[1]*c[2]-a[2]*c[1],q=a[2]*c[0]-a[0]*c[2],r=a[0]*c[1]-a[1]*c[0];
                    float sum=u+q+r;
                    if(std::abs(sum)<1e-9f || u*sum<0 || q*sum<0 || r*sum<0) continue;
                    float depth=(u*z[0]+q*z[1]+r*z[2])/sum;
                    if(depth>=best || depth< -1) continue;
                    best=depth;
                    action=obj.kind=="T0011"?0:obj.kind=="T0001"?1:b.action;
                }
            }
        }
        return action;
    }
};
}
