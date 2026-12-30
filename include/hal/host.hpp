#pragma once
#include "render.hpp"
#include "bridge.hpp"
#include "options.hpp"
#include <memory>
#include <string>
namespace hal {
struct Host: IWindow,IInput,IRenderer,IAudio { virtual void clearScene()=0;
    virtual std::string profilePath() const=0;
    // Fraction of viewport samples within a normalized depth interval.
    virtual float depthCoverage(float low,float high) const=0;
    virtual const std::vector<DeviceState>& devices() const=0;
    virtual void rescan()=0;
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
