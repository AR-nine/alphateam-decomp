#include "hal/host.hpp"
#include <stdexcept>
#include <string>
#include <cstdio>


#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "controllers.hpp"
#include "native.hpp"
#include <SDL_opengl.h>
#include <algorithm>
#include <map>
#include <atomic>
#include <SDL_mixer.h>
#if defined(_WIN32) && !defined(_WIN64)
#define GL_CALL __stdcall
#else
#define GL_CALL
#endif
namespace hal {
template<class R,class... Args> static auto proc(const char* name){
    auto p=SDL_GL_GetProcAddress(name);
    if(!p) throw std::runtime_error(name);
    return reinterpret_cast<R(GL_CALL *)(Args...)>(p);
}
using U=unsigned;
struct GL {
    struct Buffer { U vao,vbo; int count; };
    std::vector<Buffer> buffers;
    std::vector<U> textures;
    U program=0,white=0;
    int camera,model,glow,ui,haze,points,material,clockTime;
    int stream=-1;
    decltype(proc<void,U>("")) bindArray=proc<void,U>("glBindVertexArray");
    PFNGLUNIFORMMATRIX4FVPROC matrix=proc<void,int,int,unsigned char,const float*>("glUniformMatrix4fv");
    PFNGLUNIFORM1FPROC scalar=proc<void,int,float>("glUniform1f");
    decltype(proc<void,U>("")) active=proc<void,U>("glActiveTexture");
    U shader(U type,const char* src){
        U id=proc<U,U>("glCreateShader")(type);
        proc<void,U,int,const char* const*,const int*>("glShaderSource")(id,1,&src,nullptr);
        proc<void,U>("glCompileShader")(id);
        int ok=0;
        proc<void,U,U,int*>("glGetShaderiv")(id,GL_COMPILE_STATUS,&ok);
        if(!ok){
            char log[1024]{};
            proc<void,U,int,int*,char*>("glGetShaderInfoLog")(id,1024,nullptr,log);
            throw std::runtime_error(log);
        }
        return id;
    }
    GL(){
        const char* vert=R"(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 texCoord;
layout(location=3) in vec2 lmCoord;
layout(location=4) in vec4 tint;
uniform mat4 camera,model;
uniform vec4 fill;
uniform int surface;
uniform int hud;
out vec2 uv,lm;
out vec4 shade;
out vec3 pos;
void main(){
    pos=position;
    if(hud!=0){gl_Position=hud==2?camera*vec4(position,1):vec4(position,1);shade=tint;uv=texCoord;lm=vec2(0);return;}
    vec4 world=model*vec4(position,1);
    pos=world.xyz;
    gl_Position=camera*world;
    if(surface==4) gl_Position.z=gl_Position.w;
    vec3 n=normalize(mat3(transpose(inverse(model)))*normal);
    float diffuse=max(dot(n,normalize(vec3(-0.4,-0.5,0.85))),0.0);
    shade=vec4(tint.rgb*((surface==4 || surface==6)?vec3(1.):fill.rgb+fill.w*diffuse),tint.a);
    uv=texCoord;
    lm=lmCoord;
})";
        const char* frag=R"(#version 330 core
uniform sampler2D albedo,lightmap;
uniform float glow,seconds;
uniform int surface;
uniform vec4 fog,lights[8],tints[8];
uniform float distanceScale;
in vec3 pos;
uniform int hud;
in vec2 uv,lm;
in vec4 shade;
out vec4 color;
void main(){
    vec2 st=uv;
    if(hud==0 && surface>0 && surface<3)
        st+=vec2(seconds*0.022,0.012*sin(uv.x*12.0+seconds*1.8));
    vec4 s=texture(albedo,st)*shade;
    if(hud!=0){color=s;return;}
    if(s.a<0.1) discard;
    if(surface==5) s.a*=0.80;
    vec3 lit=s.rgb*(0.36+0.70*texture(lightmap,lm).rgb);
    for(int i=0;i<8;++i){
        vec3 d=pos-lights[i].xyz;
        float falloff=max(0.,1.-dot(d,d)/49000.);
        lit+=tints[i].rgb*lights[i].w*falloff*falloff*(.35+s.rgb);
    }
    if(surface==2) lit+=s.rgb*(.48+.08*sin(seconds*3.+pos.y*.02));
    if(surface==6) lit=s.rgb*1.16;
    if(surface==3) s.a*=0.16;
    float amount=smoothstep(.09,.8,1.0/(max(.0001,gl_FragCoord.w)*4000.*max(.1,distanceScale)))*fog.w*.67;
    color=vec4(mix(lit+glow*vec3(.15,.55,.26),fog.rgb,amount),s.a);
})";
        program=proc<U>("glCreateProgram")();
        auto attach=proc<void,U,U>("glAttachShader");
        for(U id:{shader(GL_VERTEX_SHADER,vert),shader(GL_FRAGMENT_SHADER,frag)}){
            attach(program,id);
            proc<void,U>("glDeleteShader")(id);
        }
        proc<void,U>("glLinkProgram")(program);
        int ok=0;
        proc<void,U,U,int*>("glGetProgramiv")(program,GL_LINK_STATUS,&ok);
        if(!ok) throw std::runtime_error("GL link failed");
        proc<void,U>("glUseProgram")(program);
        auto location=proc<int,U,const char*>("glGetUniformLocation");
        auto sampler=proc<void,int,int>("glUniform1i");
        haze=location(program,"fog");
        points=location(program,"lights[0]");
        material=location(program,"surface");
        clockTime=location(program,"seconds");
        ui=location(program,"hud");
        camera=location(program,"camera");
        model=location(program,"model");
        glow=location(program,"glow");
        sampler(location(program,"albedo"),0);
        sampler(location(program,"lightmap"),1);
        white=texture({1,1,{255,255,255,255}});
        glClearColor(.035f,.065f,.12f,1);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    }
    U texture(const Image& im){
        U id;
        glGenTextures(1,&id);
        textures.push_back(id);
        glBindTexture(GL_TEXTURE_2D,id);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,im.width,im.height,0,GL_RGBA,GL_UNSIGNED_BYTE,im.rgba.data());
        proc<void,U>("glGenerateMipmap")(GL_TEXTURE_2D);
        return id;
    }
    U geometry(const std::vector<Vertex>& v){
        Buffer b{0,0,int(v.size())};
        proc<void,int,U*>("glGenVertexArrays")(1,&b.vao);
        bindArray(b.vao);
        proc<void,int,U*>("glGenBuffers")(1,&b.vbo);
        proc<void,U,U>("glBindBuffer")(GL_ARRAY_BUFFER,b.vbo);
        proc<void,U,GLsizeiptr,const void*,U>("glBufferData")(GL_ARRAY_BUFFER,v.size()*sizeof(Vertex),v.data(),GL_STATIC_DRAW);
        auto pointer=proc<void,U,int,U,unsigned char,int,const void*>("glVertexAttribPointer");
        auto enable=proc<void,U>("glEnableVertexAttribArray");
        size_t offset=0;
        unsigned index=0;
        static_assert(sizeof(Vertex)==14*sizeof(float));
        for(int width:{3,3,2,2,4}){
            enable(index);
            pointer(index++,width,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offset));
            offset+=width*sizeof(float);
        }
        buffers.push_back(b);
        return unsigned(buffers.size()-1);
    }
    void draw(U mesh,U base,U light,const Matrix& transform,float brightness){
        const auto& b=buffers.at(mesh);
        bindArray(b.vao);
        matrix(model,1,GL_FALSE,transform.data());
        scalar(glow,brightness);
        active(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D,base?base:white);
        active(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D,light?light:white);
        glDrawArrays(GL_TRIANGLES,0,b.count);
    }
    void clear(){
        if(textures.size()>1) glDeleteTextures(int(textures.size()-1),textures.data()+1);
        textures.resize(1);
        for(auto& b:buffers){
            proc<void,int,const U*>("glDeleteBuffers")(1,&b.vbo);
            proc<void,int,const U*>("glDeleteVertexArrays")(1,&b.vao);
        }
        buffers.clear();stream=-1;
    }
    ~GL(){
        clear();
        glDeleteTextures(1,&white);
        proc<void,U>("glDeleteProgram")(program);
    }
};
class Desktop final: public Host {
    SDL_Window* window=nullptr;
    Options options;
    bool scaling=false,configured=false;
    void scaleOverlay(bool on) override {scaling=on;}
    int master=75;
    std::string keyName(int scan) const override {return SDL_GetScancodeName(SDL_Scancode(scan));}
    void configure(const Options& next,int percent) override {
        auto& v=next.v;
        if(v[Resolution]!=options.v[Resolution] || v[Mode]!=options.v[Mode]){
            SDL_SetWindowFullscreen(window,0);
            int r=v[Resolution];
            SDL_SetWindowSize(window,Options::widths[r],Options::heights[r]);
            SDL_SetWindowPosition(window,SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED);
            if(v[Mode]){
                SDL_DisplayMode mode{};
                mode.w=Options::widths[r];mode.h=Options::heights[r];
                SDL_SetWindowDisplayMode(window,&mode);
                if(SDL_SetWindowFullscreen(window,v[Mode]==1?SDL_WINDOW_FULLSCREEN_DESKTOP:SDL_WINDOW_FULLSCREEN))
                    std::fprintf(stderr,"Fullscreen: %s\n",SDL_GetError());
            }
        }
        if((v[Vsync]!=options.v[Vsync] || !configured) && SDL_GL_SetSwapInterval(v[Vsync])) std::fprintf(stderr,"VSync: %s\n",SDL_GetError());
        controllers.deadzone(v[Dead]*32767/100);
        configured=true;options=next;
        volume(percent);
    }
    Controllers controllers;
    NativePads native;
    PadBridge bridge;
    std::vector<DeviceState> samples;
    const std::vector<DeviceState>& devices() const override {return samples;}
    void rescan() override {
        controllers.clear();
        std::printf("SDL joysticks %d\n",SDL_NumJoysticks());
        for(int i=0;i<SDL_NumJoysticks();++i) controllers.add(i);
        native.scan();
        samples.clear();native.poll(samples,controllers.deadzone());controllers.sample(samples);
        for(auto& device:samples) std::printf("Input route: %s\n",device.name.c_str());
    }
    bool usingPad=false;
    void* context=nullptr;
    std::unique_ptr<GL> gl;
    std::map<const uint8_t*,Mix_Chunk*> sounds;
    std::map<const uint8_t*,std::vector<uint8_t>> stereo;
    Mix_Chunk* loop=nullptr;
    bool sound=false;
    std::atomic<unsigned> mixed{0};
    static void SDLCALL countAudio(int,void*,int len,void* user){
        static_cast<Desktop*>(user)->mixed.fetch_add(unsigned(len),std::memory_order_relaxed);
    }
    unsigned movieBytes() const override {return mixed.load(std::memory_order_relaxed);}
public:
    void init(const char*,int msaa){
        SDL_SetMainReady();
        SDL_SetHintWithPriority(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"0",SDL_HINT_DEFAULT);
#ifdef _WIN32
        SDL_SetHintWithPriority(SDL_HINT_XINPUT_ENABLED,"1",SDL_HINT_DEFAULT);
        SDL_SetHintWithPriority(SDL_HINT_DIRECTINPUT_ENABLED,"1",SDL_HINT_DEFAULT);
#endif
        if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER|SDL_INIT_JOYSTICK)) throw std::runtime_error(SDL_GetError());
        SDL_GL_SetAttribute(static_cast<SDL_GLattr>(17),3);
        SDL_GL_SetAttribute(static_cast<SDL_GLattr>(18),3);
        SDL_GL_SetAttribute(static_cast<SDL_GLattr>(21),1);
#ifdef __APPLE__
        SDL_GL_SetAttribute(static_cast<SDL_GLattr>(20),2);
#endif
        std::printf("SDL video ready\n");
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS,msaa?1:0);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES,msaa);
        window=SDL_CreateWindow("LEGO Alpha Team",0x2fff0000,0x2fff0000,1152,720,6|SDL_WINDOW_RESIZABLE);
        if(!window || !(context=SDL_GL_CreateContext(window))) throw std::runtime_error(SDL_GetError());
        std::printf("OpenGL %s\n",proc<const char*,U>("glGetString")(0x1F02));
        gl=std::make_unique<GL>();
        std::printf("Shaders ready\n");
        rescan();
        sound=SDL_Init(0x10)==0 && Mix_OpenAudio(22050,0x8010,2,512)==0;
        if(sound){
            // Reserve the score, speech and ambience separately. Simultaneous
            // agent steps must not exhaust the default five free channels.
            int channels=Mix_AllocateChannels(64);
            Mix_ReserveChannels(3);
            Mix_Volume(0,32);
            std::printf("Mixer effect channels=%d\n",channels-3);
        }
        std::printf("Mixer %s\n",sound?"ready":SDL_GetError());
    }
    ~Desktop() override {
        if(sound){
            Mix_HaltChannel(-1);
            if(loop) Mix_FreeChunk(loop);
            for(auto& entry:sounds) Mix_FreeChunk(entry.second);
            Mix_CloseAudio();
        }
        controllers.clear();
        gl.reset();
        if(context) SDL_GL_DeleteContext(context);
        if(window) SDL_DestroyWindow(window);
        SDL_Quit();
    }
    std::string profilePath() const override {
        auto dir=SDL_GetPrefPath("alphateam-decomp","campaign");
        if(!dir) return {};
        std::string result(dir);
        SDL_free(dir);
        return result+"save.json";
    }
    void volume(int percent) override {
        if(!sound) return;
        master=percent;
        Mix_Volume(-1,128*percent*options.v[Sfx]/10000);
        Mix_Volume(0,32*percent*options.v[Music]/10000);
    }
    void title(const char* text) override { SDL_SetWindowTitle(window,text); }
    void clearScene() override {if(sound) Mix_HaltChannel(-1);gl->clear();}
    int drag=0,startX=0,startY=0;
    bool moved=false,primary=false;
    Input poll() override {
        Input result{};
        bool mouse=false,desktopInput=false;
        int w,h;
        SDL_GetWindowSize(window,&w,&h);
        w=std::max(1,w);h=std::max(1,h);
        SDL_Event event{};
        while(SDL_PollEvent(&event)){
            if(event.type==SDL_MOUSEWHEEL) result.zoom+=event.wheel.y;
            if(event.type==SDL_QUIT) result.quit=true;
            if(event.type==SDL_KEYDOWN && !event.key.repeat){
                result.scan=int(event.key.keysym.scancode);
                auto key=event.key.keysym.sym;
                if(key>=SDLK_1 && key<=SDLK_9) result.slot=key-SDLK_0;
                if(key==SDLK_TAB) result.cycle=event.key.keysym.mod & KMOD_SHIFT?-1:1;
                if(key==SDLK_F1) result.help=true;
                if(key==SDLK_F3) result.debug=true;
                if(key==SDLK_l) result.link=true;
                if(key==SDLK_p) result.reverse=true;
                if(key==SDLK_q || key==SDLK_COMMA) result.turn=-1;
                if(key==SDLK_e || key==SDLK_PERIOD) result.turn=1;
                if(key==SDLK_HOME || key==SDLK_f) result.home=true;
                if(key==SDLK_t) result.rotate=true;
                if(key==SDLK_g) result.put=true;
                if(key==SDLK_DELETE || key==SDLK_BACKSPACE) result.remove=true;
                if(key==SDLK_c) result.director=true;
                if(key==SDLK_BACKQUOTE) result.cancel=true;
                if(event.key.keysym.sym==SDLK_PAGEUP) result.page=-1;
                if(event.key.keysym.sym==SDLK_PAGEDOWN) result.page=1;
                if(key==SDLK_ESCAPE) result.menu=true;
                if(key==SDLK_0) result.all=true;
                if(key==SDLK_m) result.mute=true;
                if(key==SDLK_UP || key==SDLK_DOWN) result.vertical=key==SDLK_UP?-1:1;
                if(key==SDLK_LEFT || key==SDLK_RIGHT) result.horizontal=key==SDLK_LEFT?-1:1;
                if(event.key.keysym.sym==SDLK_SPACE || event.key.keysym.sym==SDLK_RETURN) result.activate=true;
                if(event.key.keysym.sym==SDLK_r) result.reset=result.rotateKey=true;
            }
            if(event.type==SDL_MOUSEBUTTONDOWN){
                mouse=true;
                result.click=event.button.button==SDL_BUTTON_LEFT && !(SDL_GetModState()&KMOD_ALT);
                if(result.click){primary=true;result.dragX=result.dragY=0;}
                if(event.button.button==SDL_BUTTON_RIGHT) result.centerView=true;
                if(!result.click){
                    drag=event.button.button;moved=false;
                    startX=event.button.x;startY=event.button.y;
                }
                result.x=2.f*event.button.x/w-1;
                result.y=1-2.f*event.button.y/h;
            }
            if(event.type==SDL_WINDOWEVENT && event.window.event==SDL_WINDOWEVENT_FOCUS_LOST){
                drag=0;primary=false;result.dragX=result.dragY=0;
            }
            if(event.type==SDL_MOUSEMOTION && primary){
                result.dragX+=2.f*event.motion.xrel/w;
                result.dragY-=2.f*event.motion.yrel/h;
            }
            if(event.type==SDL_MOUSEBUTTONUP && event.button.button==SDL_BUTTON_LEFT) primary=false;
            if(event.type==SDL_MOUSEMOTION && drag){
                int dx=event.motion.x-startX,dy=event.motion.y-startY;
                if(moved || dx*dx+dy*dy>=25){
                    moved=true;startX=event.motion.x;startY=event.motion.y;
                    if(drag==SDL_BUTTON_LEFT || drag==SDL_BUTTON_RIGHT){result.orbit+=5.f*dx/w;result.tilt+=2.f*dy/h;}
                    else {result.panX+=2.f*dx/w;result.panY-=2.f*dy/h;}
                }
            }
            if(event.type==SDL_MOUSEBUTTONUP && drag==event.button.button){
                if(!moved){
                    result.remove=result.rightClick=drag==SDL_BUTTON_RIGHT;
                    result.rotate=drag==SDL_BUTTON_MIDDLE;
                    result.x=2.f*event.button.x/w-1;result.y=1-2.f*event.button.y/h;mouse=true;
                }
                drag=0;
            }
            if(event.type==SDL_CONTROLLERBUTTONDOWN) controllers.press(event.cbutton.which,event.cbutton.button,true);
            if(event.type==SDL_JOYBUTTONDOWN) controllers.press(event.jbutton.which,event.jbutton.button,false);
            if(event.type==SDL_JOYDEVICEADDED) controllers.add(event.jdevice.which);
            if(event.type==SDL_JOYDEVICEREMOVED){controllers.remove(event.jdevice.which);usingPad=false;}
            if(event.type==SDL_KEYDOWN || event.type==SDL_MOUSEBUTTONDOWN || event.type==SDL_MOUSEWHEEL ||
               (event.type==SDL_MOUSEMOTION && (event.motion.xrel || event.motion.yrel))) desktopInput=true;
        }
        if(!mouse){
            int x,y,w,h;
            SDL_GetMouseState(&x,&y);
            SDL_GetWindowSize(window,&w,&h);
            result.x=2.f*x/w-1;result.y=1-2.f*y/h;
        }
        result.leftHeld=primary;
        result.pointerInside=SDL_GetMouseFocus()==window;
        result.dragX*=std::max(1.f,w/(1.6f*h));result.dragY*=std::max(1.f,h*1.6f/w);
        int count=0;
        auto k=SDL_GetKeyboardState(&count);
        std::copy_n(k,std::min(count,512),result.keys.begin());
        result.dx=(k[SDL_SCANCODE_LEFT]||k[SDL_SCANCODE_A])-(k[SDL_SCANCODE_RIGHT]||k[SDL_SCANCODE_D]);
        result.dy=(k[SDL_SCANCODE_DOWN]||k[SDL_SCANCODE_S])-(k[SDL_SCANCODE_UP]||k[SDL_SCANCODE_W]);
        result.held=(k[SDL_SCANCODE_E]||k[SDL_SCANCODE_PERIOD])-(k[SDL_SCANCODE_Q]||k[SDL_SCANCODE_COMMA]);
        samples.clear();
        native.poll(samples,controllers.deadzone());
        auto sdl=controllers.sample(samples);
        result.pad=bridge.merge(samples,sdl.pressed);
        if(result.pad.hit(South) || result.pad.hit(Start)) native.rumble();
        if(desktopInput) usingPad=false;
        else if(result.pad.active()) usingPad=true;
        result.usingPad=usingPad;
        result.x*=std::max(1.f,w/(1.6f*h));result.y*=std::max(1.f,h*1.6f/w);
        result.panX*=std::max(1.f,w/(1.6f*h));result.panY*=std::max(1.f,h*1.6f/w);
        if(std::abs(result.x)>1 || std::abs(result.y)>1) result.click=result.remove=result.rotate=false;
        return result;
    }
    bool music(Bytes b,bool repeat) override {
        if(!sound) return false;
        Mix_HaltChannel(0);
        if(loop){Mix_FreeChunk(loop);loop=nullptr;}
        if(!b) return true;
        if(b.size<=18 || word(b.data)!=0x20001 || word(b.data+4)!=22050 ||
           word(b.data+12)!=0x100004 || (b.size-18)%4) return false;
        Mix_Volume(0,32*master*options.v[repeat?Music:Movie]/10000);
        loop=Mix_QuickLoad_RAW(const_cast<uint8_t*>(b.data+18),b.size-18);
        mixed=0;
        if(!repeat && !Mix_RegisterEffect(0,countAudio,nullptr,this)) return false;
        return loop && Mix_PlayChannelTimed(0,loop,repeat?-1:0,-1)==0;
    }
    bool narration(Bytes b) override {
        if(!sound) return false;
        Mix_HaltChannel(1);
        if(!b) return true;
        auto clip=sample(b);
        Mix_Volume(1,112*master*options.v[Movie]/10000);
        return clip && Mix_PlayChannelTimed(1,clip,0,-1)==1;
    }
    void ambient(Bytes b,float level) override {
        if(!sound) return;
        Mix_HaltChannel(2);
        if(!b) return;
        if(auto clip=sample(b)){
            Mix_Volume(2,int(96*std::clamp(level,0.f,1.f)*master*options.v[Sfx]/10000));
            Mix_PlayChannelTimed(2,clip,-1,-1);
        }
    }
    Mix_Chunk* sample(Bytes b){
        if(b && b.size>18 && word(b.data)==0x20001 && word(b.data+4)==22050 &&
           word(b.data+12)==0x100004 && (b.size-18)%4==0){
            auto& chunk=sounds[b.data];
            if(!chunk) chunk=Mix_QuickLoad_RAW(const_cast<uint8_t*>(b.data+18),b.size-18);
            return chunk;
        }
        if(!sound || b.size<=18 || word(b.data)!=0x10001 || word(b.data+4)!=22050 ||
           word(b.data+12)!=0x100002 || b.size%2) return nullptr;
        // SDL_mixer raw chunks must match the stereo device format.
        auto& chunk=sounds[b.data];
        if(!chunk){
            auto& pcm=stereo[b.data];
            pcm.resize(2ull*(b.size-18));
            for(unsigned i=18;i<b.size;i+=2){
                size_t j=2ull*(i-18);
                pcm[j]=pcm[j+2]=b.data[i];
                pcm[j+1]=pcm[j+3]=b.data[i+1];
            }
            chunk=Mix_QuickLoad_RAW(pcm.data(),static_cast<Uint32>(pcm.size()));
        }
        return chunk;
    }
    bool play(Bytes b) override {
        auto chunk=sample(b);
        return chunk && Mix_PlayChannelTimed(-1,chunk,0,-1)>=0;
    }
    unsigned texture(const Image& image) override {return gl->texture(image);}
    unsigned geometry(const std::vector<Vertex>& v) override {return gl->geometry(v);}
    void update(unsigned index,const std::vector<Vertex>& vertices) override {
        const auto& buffer=gl->buffers.at(index);
        if(vertices.size()!=size_t(buffer.count)) throw std::runtime_error("Changed mesh topology");
        proc<void,U,U>("glBindBuffer")(GL_ARRAY_BUFFER,buffer.vbo);
        proc<void,U,GLsizeiptr,const void*,U>("glBufferData")(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_STREAM_DRAW);
    }
    void upload(unsigned id,const Image& image) override {
        gl->active(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D,id);
        glTexSubImage2D(GL_TEXTURE_2D,0,0,0,image.width,image.height,GL_RGBA,GL_UNSIGNED_BYTE,image.rgba.data());
    }
    void environment(const Atmosphere& a) override {
        glClearColor(a.sky[0],a.sky[1],a.sky[2],1);
        auto send=proc<void,int,int,const float*>("glUniform4fv");
        gl->scalar(proc<int,U,const char*>("glGetUniformLocation")(gl->program,"distanceScale"),options.v[Fog]*.01f);
        send(gl->haze,1,a.fog.data());
        send(gl->points,8,a.lights.data());
        auto location=proc<int,U,const char*>("glGetUniformLocation");
        send(location(gl->program,"tints[0]"),8,a.colors.data());
        send(location(gl->program,"fill"),1,a.fill.data());
        gl->scalar(gl->clockTime,a.time);
    }
    void surface(int type) override {
        proc<void,int,int>("glUniform1i")(gl->material,type);
        glDepthMask(type==3 || type==4 || type==5?GL_FALSE:GL_TRUE);
    }
    void sprites(unsigned texture,const std::vector<Vertex>& vertices) override {stream(texture,vertices,true);}
    void effects(const std::vector<Vertex>& vertices) override {stream(0,vertices,true);}
    void overlay(unsigned texture,const std::vector<Vertex>& vertices) override {
        if(!scaling || options.v[Scale]==100 || (vertices.size()==6 && vertices.front().x==-1 && std::abs(vertices.front().y)==1)){
            stream(texture,vertices,false);return;
        }
        auto scaled=vertices;
        for(auto& v:scaled){v.x*=options.v[Scale]*.01f;v.y*=options.v[Scale]*.01f;}
        stream(texture,scaled,false);
    }
    void stream(unsigned texture,const std::vector<Vertex>& vertices,bool world) {
        if(vertices.empty()) return;
        if(gl->stream<0) gl->stream=int(gl->geometry(vertices));
        else {
            gl->buffers.at(gl->stream).count=int(vertices.size());
            update(gl->stream,vertices);
        }
        auto uniform=proc<void,int,int>("glUniform1i");
        glDepthMask(GL_FALSE);
        if(!world) glDisable(GL_DEPTH_TEST);
        if(texture){
            gl->active(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D,texture);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        }
        uniform(gl->ui,world?2:1);
        gl->draw(gl->stream,texture,0,Matrix{},0);
        uniform(gl->ui,0);
        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_TEST);
    }
    void begin(const Matrix& view) override {
        int w,h;
        SDL_GL_GetDrawableSize(window,&w,&h);
        int vw=std::min(w,h*8/5),vh=std::min(h,w*5/8);
        glViewport((w-vw)/2,(h-vh)/2,vw,vh);
        // Depth clears respect the write mask. Start each frame from the
        // opaque pass state even after a movie, HUD or transparent draw.
        proc<void,U>("glUseProgram")(gl->program);
        proc<void,int,int>("glUniform1i")(gl->ui,0);
        surface(0);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDisable(GL_CULL_FACE);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        gl->matrix(gl->camera,1,GL_FALSE,view.data());
    }
    void draw(U mesh,U base,U light,const Matrix& transform,float glow) override {
        gl->draw(mesh,base,light,transform,glow);
    }
    void present() override {
        if(auto error=glGetError()) throw std::runtime_error("OpenGL error "+std::to_string(error));
        SDL_GL_SwapWindow(window);
    }
    float depthCoverage(float low,float high) const override {
        GLint rect[4];
        glGetIntegerv(GL_VIEWPORT,rect);
        int w=rect[2]/2,h=rect[3]/2;
        if(!w || !h) return 0;
        std::vector<float> depth(size_t(w)*h);
        glReadPixels(rect[0]+w/2,rect[1]+h/2,w,h,GL_DEPTH_COMPONENT,GL_FLOAT,depth.data());
        return float(std::count_if(depth.begin(),depth.end(),[=](float z){return z>=low && z<=high;}))/depth.size();
    }
    void capture(const char* path) override {
        int w,h;
        SDL_GL_GetDrawableSize(window,&w,&h);
        std::vector<uint8_t> pixels(w*h*4);
        glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        for(int y=0;y<h/2;++y)
            std::swap_ranges(pixels.begin()+y*w*4,pixels.begin()+(y+1)*w*4,pixels.begin()+(h-1-y)*w*4);
        auto surf=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),w,h,32,w*4,SDL_PIXELFORMAT_RGBA32);
        if(!surf) throw std::runtime_error(SDL_GetError());
        int status=SDL_SaveBMP(surf,path);
        SDL_FreeSurface(surf);
        if(status) throw std::runtime_error(SDL_GetError());
    }
};
std::unique_ptr<Host> desktop(const char* levelName,int samples){
    auto app=std::make_unique<Desktop>();
    app->init(levelName,samples);
    return app;
}
}
