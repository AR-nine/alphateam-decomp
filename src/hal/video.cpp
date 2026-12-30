#include "hal/video.hpp"
#include <cstdio>
#include <chrono>
#include <thread>
#include <algorithm>
#include <stdexcept>
namespace hal {
bool intro(Host& host,IVideoPlayer& clip,bool sample){
    using Clock=std::chrono::steady_clock;
    std::vector<Vertex> quad;
    for(int c:{0,1,3,0,3,2}){
        float x=c&1,y=c>>1;
        quad.push_back({(2*x-1)*5/6,1-2*y,0,0,0,1,x,y,0,0,1,1,1,1});
    }
    Image image;
    if(!clip.frame(0,image)) return false;
    unsigned texture=host.texture(image);
    bool audio=host.music(clip.audio(),false);
    struct Stop {Host& h; ~Stop(){h.music({});}} stop{host};
    auto start=Clock::now();
    unsigned last=clip.count(),shown=0,lag=0;
    for(;;){
        auto input=host.poll();
        if(input.quit) return false;
        if(input.activate || input.menu || input.click) break;
        auto elapsed=std::chrono::duration<double>(Clock::now()-start).count();
        unsigned i=sample?std::min(300u,clip.count()-1):unsigned(elapsed*15);
        if(audio && !sample && elapsed<clip.count()/15.0+.2) i=host.movieBytes()/5880;
        if(i>=clip.count()) break;
        if(i!=last){
            if(!clip.frame(i,image)) throw std::runtime_error("Unable to decode AVI frame");
            ++shown;
            if(audio && !sample) lag=std::max(lag,host.movieBytes()/5880-i);
            host.upload(texture,image);
            host.begin({});
            host.overlay(texture,quad);
            if(sample) host.capture("intro.bmp");
            host.present();
            last=i;
            if(sample) return clip.frame(clip.count()-1,image);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
    std::printf("AVI rendered=%u audio=%u lag=%u elapsed=%.3f\n",shown,host.movieBytes(),lag,std::chrono::duration<double>(Clock::now()-start).count());
    return true;
}
}
