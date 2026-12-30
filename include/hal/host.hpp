#pragma once
#include "render.hpp"
#include <memory>
namespace hal {
struct Host: IWindow,IInput,IRenderer,IAudio { virtual void clearScene()=0; };
class Storage: public IFileSystem {
public:
    virtual ~Storage()=default;
};
std::unique_ptr<Storage> mount(const char* root);
std::unique_ptr<Host> desktop(const char* levelName);
}
