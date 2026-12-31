#include "hal/video.hpp"
#include <cstdio>
#include <chrono>
#include <thread>
#include <algorithm>
#include <stdexcept>
namespace hal {
bool intro(Host& host,IVideoPlayer& clip,bool sample,bool verify){
    using Clock=std::chrono::steady_clock;
    std::vector<Vertex> quad;
    for(int c:{0,1,3,0,3,2}){
        float x=c&1,y=c>>1;
        quad.push_back({(2*x-1)*5/6,1-2*y,0,0,0,1,x,y,0,0,1,1,1,1});
    }
    auto opened=Clock::now();
    Image image;
    if(!clip.frame(0,image)) return false;
    unsigned texture=host.texture(image);
    bool audio=host.music(clip.audio(),false);
    struct Stop {Host& h; ~Stop(){h.music({});}} stop{host};
    auto start=Clock::now();
    unsigned last=clip.count(),shown=0,lag=0,bytes=0;
    auto changed=start;
    double fallbackOffset=0;
    for(;;){
        auto input=host.poll();
        if(verify && shown && last>=300) input.activate=true;
        if(input.quit) return false;
        if(input.activate || input.menu || input.click || input.pad.hit(South) || input.pad.hit(Start) || input.pad.hit(East)) break;
        auto elapsed=std::chrono::duration<double>(Clock::now()-start).count();
        // On audio device loss continue from the last valid media position.
        if(audio && !sample){
            auto consumed=host.movieBytes();
            if(consumed!=bytes){bytes=consumed;changed=Clock::now();}
            else if(Clock::now()-changed>std::chrono::milliseconds(350)){
                fallbackOffset=bytes/88200.0-elapsed;
                audio=false;
                host.music({});
            }
        }
        unsigned i=sample?std::min(300u,clip.count()-1):
            audio?bytes/5880:unsigned(std::max(0.0,elapsed+fallbackOffset)*15);
        if(i>=clip.count()) break;
        if(i!=last){
            if(i && !clip.frame(i,image)) throw std::runtime_error("Unable to decode AVI frame");
            ++shown;
            if(i) host.upload(texture,image);
            host.begin({});
            host.overlay(texture,quad);
            if(sample || (verify && i>=300)) host.capture("intro.bmp");
            host.present();
            if(shown==1) std::printf("First presentation after index %.1f ms\n",
                std::chrono::duration<double,std::milli>(Clock::now()-opened).count());
            if(audio && !sample) lag=std::max(lag,std::max(i,host.movieBytes()/5880)-i);
            last=i;
            if(sample) return clip.frame(clip.count()-1,image);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
    if(shown && !sample) for(int i=1;i<=8;++i){
        for(auto& v:quad) v.r=v.g=v.b=1-i/8.f;
        host.begin({});
        host.overlay(texture,quad);
        host.present();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    std::printf("AVI rendered=%u audio=%u lag=%u elapsed=%.3f\n",shown,host.movieBytes(),lag,std::chrono::duration<double>(Clock::now()-start).count());
    return true;
}
}
