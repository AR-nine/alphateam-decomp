#include "native.hpp"
#include <cstdio>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <xinput.h>
#include <dinput.h>
#include <mmsystem.h>
#include <cstring>
namespace hal {
struct NativePads::Driver {
    HMODULE library=nullptr;
    decltype(&XInputGetState) get=nullptr;
    decltype(&XInputSetState) set=nullptr;
    IDirectInput8W* di=nullptr;
    std::vector<IDirectInputDevice8W*> sticks;
    std::vector<UINT> legacy;
    RawMap mapping;
    DWORD active=4;
    ULONGLONG stop=0;
    template<class T> void resolve(T& fn,const char* name){
        auto address=GetProcAddress(library,name);
        std::memcpy(&fn,&address,sizeof(fn));
    }
    Driver(){
        for(auto dll:{L"xinput1_4.dll",L"xinput1_3.dll",L"xinput9_1_0.dll"}){
            library=LoadLibraryExW(dll,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
            if(library){
                resolve(get,"XInputGetState");resolve(set,"XInputSetState");
                if(get) break;
                FreeLibrary(library);library=nullptr;
            }
        }
        DirectInput8Create(GetModuleHandleW(nullptr),DIRECTINPUT_VERSION,IID_IDirectInput8W,
                           reinterpret_cast<void**>(&di),nullptr);
    }
    void release(){
        for(auto s:sticks){s->Unacquire();s->Release();}
        sticks.clear();legacy.clear();
    }
    void silence(){
        if(stop && set){XINPUT_VIBRATION v{};set(active,&v);}
        stop=0;
    }
    ~Driver(){silence();release();if(di) di->Release();if(library) FreeLibrary(library);}
    static BOOL CALLBACK enumerate(const DIDEVICEINSTANCEW* info,void* ctx){
        auto& self=*static_cast<Driver*>(ctx);
        IDirectInputDevice8W* s=nullptr;
        if(FAILED(self.di->CreateDevice(info->guidInstance,&s,nullptr))) return DIENUM_CONTINUE;
        DIPROPGUIDANDPATH path{};
        path.diph={sizeof(path),sizeof(path.diph),0,DIPH_DEVICE};
        bool xbox=self.get && SUCCEEDED(s->GetProperty(DIPROP_GUIDANDPATH,&path.diph)) &&
                  (wcsstr(path.wszPath,L"IG_") || wcsstr(path.wszPath,L"ig_"));
        if(xbox || FAILED(s->SetDataFormat(&c_dfDIJoystick2)) ||
           FAILED(s->SetCooperativeLevel(GetDesktopWindow(),DISCL_BACKGROUND|DISCL_NONEXCLUSIVE))){
            s->Release();return DIENUM_CONTINUE;
        }
        s->Acquire();self.sticks.push_back(s);
        return DIENUM_CONTINUE;
    }
    void scan(){
        release();
        unsigned slots=0;
        for(unsigned i=0;get && i<4;++i){
            XINPUT_STATE state{};
            if(get(i,&state)==ERROR_SUCCESS){++slots;std::printf("XInput #%u connected\n",i);}
        }
        if(di) di->EnumDevices(DI8DEVCLASS_GAMECTRL,enumerate,this,DIEDFL_ATTACHEDONLY);
        for(UINT i=0;i<joyGetNumDevs();++i){
            JOYCAPSW caps{};JOYINFOEX pos{};pos.dwSize=sizeof(pos);pos.dwFlags=JOY_RETURNALL;
            if(!joyGetDevCapsW(i,&caps,sizeof(caps)) && !joyGetPosEx(i,&pos)) legacy.push_back(i);
        }
        std::printf("XInput slots %u/4, WinMM devices %zu, DirectInput devices %zu\n",slots,legacy.size(),sticks.size());
    }
    template<class ButtonFn> Pad old(const int* axes,int count,unsigned hat,ButtonFn held){
        auto read=[&](int i){
            int a=mapping.axes[i];
            return a>=0 && a<count?axis(axes[a],mapping.dead):0.f;
        };
        Pad p{read(0),read(1),read(2),read(3),std::max(0.f,read(4)),std::max(0.f,read(5))};
        p.down=pov(hat);
        for(int i=0;i<ButtonCount;++i) if(mapping.buttons[i]>=0 && held(mapping.buttons[i])) p.down|=1u<<i;
        return p;
    }
};
NativePads::NativePads():driver(new Driver){}
NativePads::~NativePads()=default;
void NativePads::scan(){driver->scan();}
void NativePads::rumble(){
    auto& d=*driver;
    if(d.set && d.active<4){
        XINPUT_VIBRATION v{14000,7500};
        if(!d.set(d.active,&v)) d.stop=GetTickCount64()+90;
    }
}
void NativePads::poll(std::vector<DeviceState>& devices,int dead){
    auto& d=*driver;
    d.mapping.dead=dead;
    if(d.stop && GetTickCount64()>=d.stop) d.silence();
    unsigned slots=0;
    for(unsigned i=0;d.get && i<4;++i){
        XINPUT_STATE state{};
        if(d.get(i,&state)) continue;
        ++slots;
        auto& x=state.Gamepad;
        Pad p{axis(x.sThumbLX,dead),axis(-x.sThumbLY,dead),axis(x.sThumbRX,dead),axis(-x.sThumbRY,dead),
              axis(x.bLeftTrigger*32767/255,dead),axis(x.bRightTrigger*32767/255,dead)};
        p.down=xbuttons(x.wButtons);
        if(p.active() && d.active!=i){d.silence();d.active=i;}
        devices.push_back({"XInput #"+std::to_string(i),p});
    }
    size_t direct=0;
    for(auto s:d.sticks){
        DIJOYSTATE2 j{};
        j.lX=j.lY=j.lZ=j.lRx=j.lRy=j.lRz=j.rglSlider[0]=j.rglSlider[1]=32767;
        if(FAILED(s->Poll())){s->Acquire();s->Poll();}
        if(FAILED(s->GetDeviceState(sizeof(j),&j))) continue;
        int a[]={int(j.lX-32767),int(j.lY-32767),int(j.lZ-32767),int(j.lRx-32767),
                 int(j.lRy-32767),int(j.lRz-32767),int(j.rglSlider[0]-32767),int(j.rglSlider[1]-32767)};
        auto p=d.old(a,8,j.rgdwPOV[0],[&](int i){return i<128 && (j.rgbButtons[i]&128);});
        devices.push_back({"DirectInput #"+std::to_string(direct++),p});
    }
    if(!direct && !slots) for(auto id:d.legacy){
        JOYCAPSW c{};JOYINFOEX j{};j.dwSize=sizeof(j);j.dwFlags=JOY_RETURNALL;
        if(joyGetDevCapsW(id,&c,sizeof(c)) || joyGetPosEx(id,&j)) continue;
        int a[]={signedRange(j.dwXpos,c.wXmin,c.wXmax),signedRange(j.dwYpos,c.wYmin,c.wYmax),
                 signedRange(j.dwZpos,c.wZmin,c.wZmax),signedRange(j.dwRpos,c.wRmin,c.wRmax),
                 signedRange(j.dwUpos,c.wUmin,c.wUmax),signedRange(j.dwVpos,c.wVmin,c.wVmax)};
        auto p=d.old(a,6,(c.wCaps&JOYCAPS_HASPOV)?j.dwPOV:65535,[&](int i){return i<32 && (j.dwButtons&(1u<<i));});
        devices.push_back({"WinMM #"+std::to_string(id),p});
    }
}
}
#else
namespace hal {
struct NativePads::Driver {};
NativePads::NativePads()=default;
NativePads::~NativePads()=default;
void NativePads::scan(){}
void NativePads::poll(std::vector<DeviceState>&,int){}
void NativePads::rumble(){}
}
#endif
