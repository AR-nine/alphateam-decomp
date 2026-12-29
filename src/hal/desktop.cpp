#include "hal/host.hpp"
#include <stdexcept>
#include <string>
#include <cstdio>


#define SDL_MAIN_HANDLED
#include <SDL.h>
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
    decltype(proc<void,U>("")) clear=proc<void,U>("glClear");
    void (GL_CALL *draw)(U,int,int)=proc<void,U,int,int>("glDrawArrays");
    void (GL_CALL *uniform)(int,float,float,float,float)=proc<void,int,float,float,float,float>("glUniform4f");
    int location=-1,points=-1;
    void (GL_CALL *pairs)(int,int,const float*)=proc<void,int,int,const float*>("glUniform2fv");
    U shader(U type,const char* src){
        U id=proc<U,U>("glCreateShader")(type);
        proc<void,U,int,const char* const*,const int*>("glShaderSource")(id,1,&src,nullptr);
        proc<void,U>("glCompileShader")(id);
        int ok=0;
        proc<void,U,U,int*>("glGetShaderiv")(id,0x8B81,&ok);
        if(!ok){
            char log[1024]{};
            proc<void,U,int,int*,char*>("glGetShaderInfoLog")(id,1024,nullptr,log);
            throw std::runtime_error(log);
        }
        return id;
    }
    explicit GL(Bytes image){
        if(image.size<18+32*32*3 || image.data[0] || image.data[1] || image.data[2]!=2 ||
           word(image.data+12)!=0x00200020 || image.data[16]!=24)
            throw std::runtime_error("Expected 32x32 BGR TGA");
        U vao=0,texture=0;
        proc<void,int,U*>("glGenVertexArrays")(1,&vao);
        proc<void,U>("glBindVertexArray")(vao);
        proc<void,int,U*>("glGenTextures")(1,&texture);
        proc<void,U,U>("glBindTexture")(0x0DE1,texture);
        proc<void,U,U,int>("glTexParameteri")(0x0DE1,0x2801,0x2601);
        proc<void,U,int,int,int,int,int,U,U,const void*>("glTexImage2D")(
            0x0DE1,0,0x8051,32,32,0,0x80E0,0x1401,image.data+18);
        const char* vert=R"(#version 330 core
uniform vec4 pose;
uniform vec2 points[3];
out vec2 uv;
void main(){
    if(pose.w<0.0){ uv=vec2(0); gl_Position=vec4(points[gl_VertexID],0,1); return; }
    uv=vec2(gl_VertexID&1,gl_VertexID>>1);
    gl_Position=vec4(pose.xy+(uv-0.5)*vec2(0.07,0.1),0,1);
})";
        const char* frag=R"(#version 330 core
uniform sampler2D tex;
uniform vec4 pose;
in vec2 uv;
out vec4 color;
void main(){
    if(pose.w<0.0){ color=vec4(0.14,0.27,0.34,1); return; }
    vec4 s=texture(tex,uv);
    if(s.a<0.5 || all(equal(s.rgb,vec3(1,0,1)))) discard;
    vec3 tint=mix(vec3(0.68,0.84,1),vec3(1,0.58,0.14),pose.w);
    color=vec4((0.4+s.rgb)*tint*pose.z,1);
})";
        U program=proc<U>("glCreateProgram")();
        auto attach=proc<void,U,U>("glAttachShader");
        attach(program,shader(0x8B31,vert));
        attach(program,shader(0x8B30,frag));
        proc<void,U>("glLinkProgram")(program);
        int ok=0;
        proc<void,U,U,int*>("glGetProgramiv")(program,0x8B82,&ok);
        if(!ok) throw std::runtime_error("GL link failed");
        proc<void,U>("glUseProgram")(program);
        points=proc<int,U,const char*>("glGetUniformLocation")(program,"points[0]");
        location=proc<int,U,const char*>("glGetUniformLocation")(program,"pose");
        proc<void,float,float,float,float>("glClearColor")(0.03f,0.06f,0.10f,1.f);
    }
};
class Desktop final: public Host {
    SDL_Window* window=nullptr;
    SDL_GameController* pad=nullptr;
    void* context=nullptr;
    std::unique_ptr<GL> gl;
    Mix_Chunk* chunk=nullptr;
    bool sound=false;
public:
    void init(Bytes image,const char* levelName){
        SDL_SetMainReady();
        if(SDL_Init(0x2020)) throw std::runtime_error(SDL_GetError());
        SDL_GL_SetAttribute(static_cast<SDL_GLattr>(17),3);
        SDL_GL_SetAttribute(static_cast<SDL_GLattr>(18),3);
        SDL_GL_SetAttribute(static_cast<SDL_GLattr>(21),1);
#ifdef __APPLE__
        SDL_GL_SetAttribute(static_cast<SDL_GLattr>(20),2);
#endif
        std::printf("SDL video ready\n");
        window=SDL_CreateWindow((std::string("Alpha | ")+levelName+" | PUZ viewer").c_str(),0x2fff0000,0x2fff0000,960,672,6);
        if(!window || !(context=SDL_GL_CreateContext(window))) throw std::runtime_error(SDL_GetError());
        std::printf("OpenGL %s\n",proc<const char*,U>("glGetString")(0x1F02));
        gl=std::make_unique<GL>(image);
        std::printf("Shaders ready\n");
        for(int i=0;i<SDL_NumJoysticks() && !pad;++i)
            if(SDL_IsGameController(i)) pad=SDL_GameControllerOpen(i);
        sound=SDL_Init(0x10)==0 && Mix_OpenAudio(22050,0x8010,1,1024)==0;
        std::printf("Mixer %s\n",sound?"ready":SDL_GetError());
    }
    ~Desktop() override {
        if(sound){
            Mix_HaltChannel(-1);
            if(chunk) Mix_FreeChunk(chunk);
            Mix_CloseAudio();
        }
        if(pad) SDL_GameControllerClose(pad);
        if(context) SDL_GL_DeleteContext(context);
        if(window) SDL_DestroyWindow(window);
        SDL_Quit();
    }
    Input poll() override {
        Input result{};
        SDL_Event event{};
        while(SDL_PollEvent(&event)){
            if(event.type==SDL_QUIT) result.quit=true;
            if(event.type==SDL_KEYDOWN && !event.key.repeat){
                if(event.key.keysym.sym==SDLK_ESCAPE) result.quit=true;
                if(event.key.keysym.sym==SDLK_SPACE) result.activate=true;
            }
            if(event.type==SDL_MOUSEBUTTONDOWN && event.button.button==SDL_BUTTON_LEFT)
                result.activate=true;
            if(event.type==SDL_CONTROLLERBUTTONDOWN && event.cbutton.button==SDL_CONTROLLER_BUTTON_A)
                result.activate=true;
        }
        auto k=SDL_GetKeyboardState(nullptr);
        result.dx=k[SDL_SCANCODE_LEFT]-k[SDL_SCANCODE_RIGHT];
        result.dy=k[SDL_SCANCODE_DOWN]-k[SDL_SCANCODE_UP];
        return result;
    }
    bool play(Bytes b) override {
        if(!sound || b.size<=18 || word(b.data)!=0x10001 || word(b.data+4)!=22050 ||
           word(b.data+12)!=0x100002 || b.size%2) return false;
        if(chunk){ Mix_HaltChannel(0); Mix_FreeChunk(chunk); }
        chunk=Mix_QuickLoad_RAW(const_cast<uint8_t*>(b.data+18),b.size-18);
        return chunk && Mix_PlayChannelTimed(0,chunk,0,-1)>=0;
    }
    void begin() override { gl->clear(0x4000); }
    void triangle(const float* xy) override {
        gl->uniform(gl->location,0,0,0,-1);
        gl->pairs(gl->points,3,xy);
        gl->draw(2,0,3);
    }
    void marker(float x,float y,float light,bool active) override {
        gl->uniform(gl->location,x,y,light,active?1.f:0.f);
        gl->draw(5,0,4);
    }
    void present() override { SDL_GL_SwapWindow(window); }
};
std::unique_ptr<Host> desktop(Bytes image,const char* levelName){
    auto app=std::make_unique<Desktop>();
    app->init(image,levelName);
    return app;
}
}
