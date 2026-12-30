#pragma once
#include "hal.hpp"
#include <istream>
#include <vector>
namespace hal {
struct Avi {
    struct Packet {unsigned offset,size;};
    std::vector<Packet> frames;
    std::vector<uint8_t> pcm;
    bool index(std::istream&);
};
}
