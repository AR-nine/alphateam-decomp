#include "hal/video.hpp"
#include <fstream>
#include <chrono>
#include <thread>
#include <algorithm>
#include <stdexcept>
namespace hal {
namespace {
constexpr unsigned pixels=640*480,stride=pixels*3/2;
struct Cache final: IVideoPlayer {
    std::ifstream file;
    unsigned length=0;
    std::vector<uint8_t> pcm,yuv;
    explicit Cache(const std::filesystem::path& path):file(path,std::ios::binary){
        uint8_t h[12];
        if(!file.read(reinterpret_cast<char*>(h),12) || !equal({h,4},"ATV1")) return;
        auto frames=word(h+4),bytes=word(h+8);
        if(!frames || frames>1632 || bytes!=frames*5880) return;
        file.seekg(0,std::ios::end);
        if(file.tellg()!=std::streamoff(30+bytes+stride*frames)) return;
        file.seekg(12);
        pcm.resize(18+bytes);
        if(!file.read(reinterpret_cast<char*>(pcm.data()),pcm.size()) ||
            word(pcm.data())!=0x20001 || word(pcm.data()+4)!=22050 || word(pcm.data()+12)!=0x100004) return;
        yuv.resize(stride);
        length=frames;
    }
    unsigned count() const override {return length;}
    Bytes audio() const override {return {pcm.data(),uint32_t(pcm.size())};}
    bool frame(unsigned i,Image& out) override {
        if(i>=length) return false;
        file.seekg(12+pcm.size()+i*stride);
        if(!file.read(reinterpret_cast<char*>(yuv.data()),stride)) return false;
        out.width=640;out.height=480;out.rgba.resize(pixels*4);
        auto clip=[](int c){return std::clamp((c+128)/256,0,255);};
        for(unsigned p=0;p<pixels;++p){
            unsigned q=pixels+p/1280*320+p%640/2;
            int y=298*(int(yuv[p])-16),u=int(yuv[q])-128,v=int(yuv[q+pixels/4])-128;
            out.rgba[4*p]=clip(y+409*v);
            out.rgba[4*p+1]=clip(y-100*u-208*v);
            out.rgba[4*p+2]=clip(y+516*u);
            out.rgba[4*p+3]=255;
        }
        return true;
    }
};
}
std::unique_ptr<IVideoPlayer> video(const std::filesystem::path& path){
    auto v=std::make_unique<Cache>(path);
    if(!v->count()) return {};
    return v;
}
bool intro(Host& host,IVideoPlayer& clip,bool sample){
    using Clock=std::chrono::steady_clock;
    std::vector<Vertex> quad;
    for(int c:{0,1,3,0,3,2}){
        float x=c&1,y=c>>1;
        quad.push_back({(2*x-1)*5/6,1-2*y,0,0,0,1,x,y,0,0,1,1,1,1});
    }
    Image image;
    if(!clip.frame(0,image)) return true;
    unsigned texture=host.texture(image);
    host.music(clip.audio(),false);
    struct Stop {Host& h; ~Stop(){h.music({});}} stop{host};
    auto start=Clock::now();
    unsigned last=clip.count();
    for(;;){
        auto input=host.poll();
        if(input.quit) return false;
        if(input.activate || input.menu || input.click) break;
        unsigned i=sample?std::min(300u,clip.count()-1):unsigned(std::chrono::duration<double>(Clock::now()-start).count()*15);
        if(i>=clip.count()) break;
        if(i!=last){
            if(!clip.frame(i,image)) break;
            host.upload(texture,image);
            host.begin({});
            host.overlay(texture,quad);
            if(sample) host.capture("intro.bmp");
            host.present();
            last=i;
            if(sample) break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
    return true;
}
}
