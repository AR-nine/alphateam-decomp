#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "hal/video.hpp"
#include "hal/avi.hpp"
#include <fstream>
#include <cstring>
#include <stdexcept>
#include <cstdio>
namespace hal {
namespace {
// Pin the public libavcodec 61 / libavutil 59 ABI. Only read the
// documented AVFrame prefix. All allocations belong to FFmpeg.
struct FrameView {
    uint8_t* planes[8];
    int lines[8];
    uint8_t** extended;
    int width,height,samples,format;
};
struct Library {
    void* handle;
    explicit Library(const char* name):handle(SDL_LoadObject(name)){
        if(!handle) throw std::runtime_error(SDL_GetError());
    }
    ~Library(){SDL_UnloadObject(handle);}
    template<class F> F get(const char* key){
        auto fn=SDL_LoadFunction(handle,key);
        if(!fn) throw std::runtime_error(key);
        return reinterpret_cast<F>(fn);
    }
};
#ifdef _WIN32
#define AVLIB(name,v) name "-" v ".dll"
#elif defined(__APPLE__)
#define AVLIB(name,v) "lib" name "." v ".dylib"
#else
#define AVLIB(name,v) "lib" name ".so." v
#endif
struct Decoder final:IVideoPlayer {
    Library util{AVLIB("avutil","59")},codec{AVLIB("avcodec","61")},scale{AVLIB("swscale","8")};
    std::ifstream file;
    Avi avi;
    unsigned next=0;
    void *ctx=nullptr,*packet=nullptr,*frameData=nullptr,*converter=nullptr;
    bool have=false;
    using Release=void(*)(void**);
    Release freeCtx=codec.get<Release>("avcodec_free_context");
    Release freePacket=codec.get<Release>("av_packet_free");
    Release freeFrame=util.get<Release>("av_frame_free");
    void (*freeScale)(void*)=scale.get<decltype(freeScale)>("sws_freeContext");
    uint8_t* (*alloc)(size_t)=util.get<decltype(alloc)>("av_mallocz");
    void (*release)(void*)=util.get<decltype(release)>("av_free");
    int (*wrap)(void*,uint8_t*,int)=codec.get<decltype(wrap)>("av_packet_from_data");
    void (*unref)(void*)=codec.get<decltype(unref)>("av_packet_unref");
    int (*send)(void*,const void*)=codec.get<decltype(send)>("avcodec_send_packet");
    int (*receive)(void*,void*)=codec.get<decltype(receive)>("avcodec_receive_frame");
    int (*convert)(void*,uint8_t* const*,const int*,int,int,uint8_t* const*,const int*)=
        scale.get<decltype(convert)>("sws_scale");
    ~Decoder() override {
        if(converter) freeScale(converter);
        freeFrame(&frameData);freePacket(&packet);freeCtx(&ctx);
    }
    bool open(const std::filesystem::path& path){
        file.open(path,std::ios::binary);
        if(!avi.index(file)) return false;
        auto decoder=codec.get<void*(*)(const char*)>("avcodec_find_decoder_by_name")("indeo5");
        if(!decoder) return false;
        ctx=codec.get<void*(*)(void*)>("avcodec_alloc_context3")(decoder);
        packet=codec.get<void*(*)()>("av_packet_alloc")();
        frameData=util.get<void*(*)()>("av_frame_alloc")();
        if(!ctx || !packet || !frameData) return false;
        util.get<int(*)(void*,const char*,const char*,int)>("av_opt_set")(ctx,"video_size","640x480",0);
        return codec.get<int(*)(void*,void*,void*)>("avcodec_open2")(ctx,decoder,nullptr)>=0;
    }
    Bytes audio() const override {return {avi.pcm.data(),uint32_t(avi.pcm.size())};}
    unsigned count() const override {return unsigned(avi.frames.size());}
    Image previous{};
    bool frame(unsigned index,Image& out) override {
        if(index>=count() || index+1<next) return false;
        while(next<=index){
            auto chunk=avi.frames[next++];
            file.seekg(chunk.offset);
            auto bytes=alloc(chunk.size+64);
            if(!bytes) return false;
            if(!file.read(reinterpret_cast<char*>(bytes),chunk.size) || wrap(packet,bytes,int(chunk.size))<0){
                release(bytes);return false;
            }
            int status=send(ctx,packet);
            unref(packet);
            if(status<0) return false;
            status=receive(ctx,frameData);
            if(status==-11 && have) continue; // AVERROR(EAGAIN) on IV50 repeat packets
            if(status<0) return false;
            FrameView view{};
            std::memcpy(&view,frameData,sizeof(view));
            if(view.width!=640 || view.height!=480 || view.format<0) return false;
            if(!converter){
                using Create=void*(*)(int,int,int,int,int,int,int,void*,void*,const double*);
                int rgba=util.get<int(*)(const char*)>("av_get_pix_fmt")("rgba");
                converter=scale.get<Create>("sws_getContext")(640,480,view.format,640,480,rgba,2,nullptr,nullptr,nullptr);
                if(!converter) return false;
                previous.width=640;previous.height=480;previous.rgba.resize(640*480*4);
            }
            int stride[4]={640*4};
            uint8_t* dst[4]={previous.rgba.data()};
            if(convert(converter,view.planes,view.lines,0,480,dst,stride)!=480) return false;
            have=true;
        }
        out=previous;
        return have;
    }
};
}
std::unique_ptr<IVideoPlayer> video(const std::filesystem::path& path){
    try{
        auto decoder=std::make_unique<Decoder>();
        if(decoder->open(path)) return decoder;
    }catch(const std::exception& e){std::fprintf(stderr,"FFmpeg: %s\n",e.what());}
    return {};
}
}
