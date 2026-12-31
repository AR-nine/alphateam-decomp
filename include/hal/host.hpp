#pragma once
#include "render.hpp"
#include <algorithm>
#include "bridge.hpp"
#include "options.hpp"
#include <memory>
#include <string>
namespace hal {
// Legacy screen coordinates are normalized over the authored 1152x720 canvas.
// The HUD fits a centered 4:3 rectangle. The lens retains vertical FOV.
struct DisplayFit {
    float x=1,y=1,lens=1;
    static DisplayFit fit(int w,int h,int percent){
        float aspect=w>0 && h>0?float(w)/h:1.6f;
        float scale=percent*.01f;
        return {scale*std::min(1.f,4.f/(3*aspect)),scale*std::min(1.f,.75f*aspect),1.6f/aspect};
    }
    Matrix projectView(Matrix m) const {
        for(int i=0;i<16;i+=4) m[i]*=lens;
        return m;
    }
};
struct Host: IWindow,IInput,IRenderer,IAudio { virtual void clearScene()=0;
    virtual std::string profilePath() const=0;
    // Fraction of viewport samples within a normalized depth interval.
    virtual float depthCoverage(float low,float high) const=0;
    virtual const std::vector<DeviceState>& devices() const=0;
    virtual void rescan()=0;
    virtual DisplayFit display() const {return {};}
    virtual void scaleOverlay(bool)=0;
    virtual void configure(const Options&,int)=0;
    virtual std::string keyName(int) const=0;
    virtual void volume(int)=0;
 };
class Storage: public IFileSystem {
public:
    virtual ~Storage()=default;
};
std::unique_ptr<Storage> mount(const char* root);
std::unique_ptr<Host> desktop(const char* levelName,int samples=0);
}
