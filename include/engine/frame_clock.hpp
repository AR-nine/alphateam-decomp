#pragma once
#include <chrono>
#include <cmath>

namespace engine {
// Presentation deadlines are independent of the 60 Hz simulation.
struct FrameClock {
    using Clock=std::chrono::steady_clock;
    using Time=Clock::time_point;
    Time next{},sample{};
    unsigned frames=0,rate=0;
    int limit=-1;
    void configure(int hz,Time now){
        if(limit==hz) return;
        limit=hz;
        next=sample=now;
        frames=rate=0;
    }
    void presented(Time now){
        ++frames;
        double seconds=std::chrono::duration<double>(now-sample).count();
        if(seconds>=.5){
            rate=unsigned(std::round(frames/seconds));
            frames=0;
            sample=now;
        }
        if(!limit){next=now;return;}
        auto period=std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1./limit));
        next+=period;
        // Don't burst through missed frames after loading or a slow swap.
        if(next<now) next=now;
    }
};
}
