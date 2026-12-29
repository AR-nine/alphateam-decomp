#include "engine/world.hpp"
#include "hal/host.hpp"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <stdexcept>
#include <thread>
#include <filesystem>

#include "engine/mesh.hpp"
#include <array>
#include <vector>
using Triangle=std::array<float,6>;
static void project(const engine::Shape& shape,void* context){
    auto& lines=*static_cast<std::vector<Triangle>*>(context);
    for(unsigned f=0;f<shape.faces;++f){
        Triangle t{};
        for(unsigned k=0;k<3;++k){
            auto index=shape.indices+6*f+2*k;
            auto xyz=shape.xyz+12*(index[0]+256u*index[1]);
            float p[3];
            for(int axis=0;axis<3;++axis){
                auto bits=hal::word(xyz+4*axis);
                std::memcpy(&p[axis],&bits,4);
            }
            t[2*k]=(p[0]-p[1])/1500.f;
            t[2*k+1]=(p[0]+p[1]+2*p[2])/2100.f;
        }
        lines.push_back(t);
    }
}

int main(int argc,char** argv) try {
    bool headless=argc>1 && std::strcmp(argv[1],"--headless")==0;
    int first=headless?2:1;
    std::setvbuf(stdout,nullptr,_IONBF,0);
    namespace fs=std::filesystem;
    auto root=fs::path("extracted_game");
    if(argc<=first && !fs::is_directory(root)){
        auto base=fs::absolute(argv[0]).parent_path();
        root=base/"extracted_game";
        if(!fs::is_directory(root)) root=base.parent_path().parent_path()/"extracted_game";
    }
    auto disk=hal::mount(argc>first?argv[first]:root.u8string().c_str());
    const char* levelName=argc>first+1?argv[first+1]:"M1010.PUZ";
    std::printf("level=%s\n",levelName);
    engine::Resources resources{*disk};
    engine::World world{};
    auto level=resources.get("etc.pac",levelName);
    auto texture=resources.get("map.PAC","160b.tga");
    auto beep=resources.get("audio.pac","beep004.dds");
    if(!world.parse(level) || !texture || !beep) throw std::runtime_error("Invalid startup assets");
    std::printf("actors=%u texture=%u sound=%u\n",unsigned(world.count),unsigned(texture.size),unsigned(beep.size));
    std::vector<Triangle> lines;
    for(unsigned i=0;i<world.count;++i){
        auto kind=world.actors[i].kind;
        if(kind.size!=5 || kind.data[0]!='E') continue;
        char file[]="E0000.FIN";
        std::memcpy(file,kind.data,5);
        auto model=resources.get("fin.pac",file);
        if(!engine::scan(model,project,&lines)) throw std::runtime_error(file);
        std::printf("%s triangles=%u\n",file,unsigned(lines.size()));
        break;
    }
    std::unique_ptr<hal::Host> host;
#ifdef DESKTOP
    if(!headless) host=hal::desktop(texture,levelName);
#else
    headless=true;
#endif
    if(headless) world.signal("panel");
    using Clock=std::chrono::steady_clock;
    auto start=Clock::now();
    float cx=0,cy=0;
    while(!headless || world.ticks<300){
        if(host){
            auto input=host->poll();
            if(input.quit) break;
            if(input.activate && world.signal("panel")) std::printf("panel activated, audio=%d\n",int(host->play(beep)));
            cx+=input.dx*0.01f;
            cy+=input.dy*0.01f;
        }
        world.tick();
        if(host){
            host->begin();
            for(auto t:lines){
                for(int j=0;j<6;j+=2){t[j]+=cx; t[j+1]+=cy;}
                host->triangle(t.data());
            }
            for(uint32_t i=0;i<world.count;++i){
                auto& a=world.actors[i];
                if(a.kind.size && a.kind.data[0]=='E') continue;
                float light=a.active?0.85f+0.15f*std::cos(a.age*0.09f):0.65f;
                host->marker((a.x-a.y)/1500.f+cx,(a.x+a.y+2*a.z)/2100.f+cy,light,a.active);
            }
            host->present();
            if(world.ticks==1 || world.ticks==300) std::printf("presented=%u\n",unsigned(world.ticks));
        }
        std::this_thread::sleep_until(start+std::chrono::nanoseconds(world.ticks*1000000000LL/60));
    }
    std::printf("ticks=%u goal=%d\n",unsigned(world.ticks),int(world.solved));
    return headless && argc<=first+1 && !world.solved?2:0;
} catch(const std::exception& e){
    std::fprintf(stderr,"%s\n",e.what());
    return 1;
}
