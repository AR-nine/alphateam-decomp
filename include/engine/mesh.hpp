#pragma once
#include "hal/hal.hpp"
namespace engine {
struct Shape {
    const uint8_t* xyz;
    const uint8_t* indices;
    unsigned vertices,faces;
};
using Visitor=void (*)(const Shape&,void*);
unsigned scan(hal::Bytes model,Visitor visitor=nullptr,void* context=nullptr);
}
