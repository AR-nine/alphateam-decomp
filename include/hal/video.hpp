#pragma once
#include "host.hpp"
#include <filesystem>
namespace hal {
struct IVideoPlayer {
    virtual ~IVideoPlayer()=default;
    virtual Bytes audio() const=0;
    virtual bool frame(unsigned index,Image&)=0;
    virtual unsigned count() const=0;
};
std::unique_ptr<IVideoPlayer> video(const std::filesystem::path&);
bool intro(Host&,IVideoPlayer&,bool sample,bool verify=false);
}
