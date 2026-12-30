#include "engine/scene.hpp"
#include "hal/host.hpp"
#include <chrono>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <thread>

int main(int argc,char** argv) try {
    const bool smoke=argc>1 && std::strcmp(argv[1],"--smoke")==0;
    bool headless=argc>1 && std::strcmp(argv[1],"--headless")==0;
    int first=(headless || smoke)?2:1;
    std::setvbuf(stdout,nullptr,_IONBF,0);
    namespace fs=std::filesystem;
    fs::path root="extracted_game";
    if(argc<=first && !fs::is_directory(root)){
        auto base=fs::absolute(argv[0]).parent_path();
        for(int n=0;n<4;++n,base=base.parent_path()){
            root=base/"extracted_game";
            if(fs::is_directory(root)) break;
        }
    }
    auto disk=hal::mount(argc>first?argv[first]:root.u8string().c_str());
    const char* levelName=argc>first+1?argv[first+1]:"M1010.PUZ";
    engine::Resources resources{*disk};
    engine::World world{};
    if(!world.parse(resources.get("Etc.pac",levelName))) throw std::runtime_error("Invalid puzzle");
    std::printf("level=%s actors=%u\n",levelName,unsigned(world.count));
    std::unique_ptr<hal::Host> host;
#ifdef DESKTOP
    if(!headless) host=hal::desktop(levelName);
#else
    if(smoke) throw std::runtime_error("Rebuild with DESKTOP=ON");
    headless=true;
#endif
    engine::Scene scene(resources,host.get());
    std::vector<engine::Instance> objects;
    for(unsigned i=0;i<world.count;++i){
        auto& obj=objects.emplace_back(world.actors[i]);
        if(obj.visible) scene.load(obj.kind);
    }
    std::printf("textures=%zu\n",scene.textureCount());
    if(headless) world.signal("panel");
    using Clock=std::chrono::steady_clock;
    auto start=Clock::now();
    float cx=0,cy=-.19f,zoom=1.09f;
    while(!(headless || smoke) || world.ticks<300){
        if(host){
            auto input=host->poll();
            if(input.quit) break;
            if(input.activate) world.signal("panel");
            float nextZoom=std::clamp(zoom+.16f*input.zoom,.75f,4.0f);
            cx*=nextZoom/zoom;
            cy*=nextZoom/zoom;
            zoom=nextZoom;
            cx+=input.dx*.02f;
            cy+=input.dy*.02f;
        }
        world.tick();
        if(host){
            host->begin(engine::camera(cx,cy,zoom));
            for(unsigned i=0;i<world.count;++i){
                const auto& obj=objects[i];
                if(obj.visible) scene.draw(obj.kind,obj.matrix(),world.actors[i].active?.7f:0);
            }
            if(smoke && world.ticks==60) host->capture("frame.bmp");
            host->present();
        }
        std::this_thread::sleep_until(start+std::chrono::nanoseconds(world.ticks*1000000000LL/60));
    }
    std::printf("ticks=%u goal=%d\n",unsigned(world.ticks),int(world.solved));
    return (smoke && world.ticks!=300) || (headless && argc<=first+1 && !world.solved)?2:0;
} catch(const std::exception& e){
    std::fprintf(stderr,"%s\n",e.what());
    return 1;
}
