#pragma once
#include "hal/render.hpp"
namespace engine {
enum class Motion { Rest, Run, Press, Idle, Fidget, Victory, Opening, Fall, LoseBalance, Jump, Zap, Land,
    Impact, ClimbUp, ClimbDown, Water, Magma, Goo, Foliage, Launch, Ride, Gadget, Turbo, Speak, Walk, Defeat, Explosion };
struct Playback {
    Motion motion=Motion::Rest;
    unsigned tick=0;
    float sample(float start,float end) const;
};
struct Key {
    float time;
    std::array<float,4> value;
};
struct Track {
    std::vector<Key> rotation,position;
    hal::Matrix sample(float time) const;
};
}
