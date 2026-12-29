#pragma once
#include "hal.hpp"
#include <memory>
namespace hal {
struct Host: IWindow,IInput,IRenderer,IAudio {};
class Storage: public IFileSystem {
public:
    virtual ~Storage()=default;
};
std::unique_ptr<Storage> mount(const char* root);
std::unique_ptr<Host> desktop(Bytes texture,const char* levelName);
}
