#pragma once
#include "hal/bridge.hpp"
#include <memory>
namespace hal {
class NativePads {
    struct Driver;
    std::unique_ptr<Driver> driver;
public:
    NativePads();
    ~NativePads();
    void scan();
    void poll(std::vector<DeviceState>&,int);
    void rumble();
};
}
