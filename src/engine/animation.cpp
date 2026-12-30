#include "engine/animation.hpp"
#include "engine/scene.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace engine {
float Playback::sample(float start,float end) const {
    if(motion==Motion::Rest || end<=start) return start;
    if(motion==Motion::LoseBalance || motion==Motion::Jump || motion==Motion::Land)
        return start+(end-start)*std::min(1.f,tick/23.f);
    if(motion==Motion::ClimbUp || motion==Motion::ClimbDown || motion==Motion::Gadget)
        return start+(end-start)*std::min(1.f,tick/100.f);
    if(motion==Motion::Speak || motion==Motion::Walk || motion==Motion::Ride || motion==Motion::Turbo) return start+std::fmod(tick*80.f,end-start);
    if(motion==Motion::Impact || motion==Motion::Launch || motion==Motion::Water ||
       motion==Motion::Magma || motion==Motion::Goo || motion==Motion::Foliage)
        return std::min(end,start+tick*80.f);
    if(motion==Motion::Defeat || motion==Motion::Zap || motion==Motion::Victory || motion==Motion::Opening) return std::min(end,start+tick*80.f);
    if(motion==Motion::Fall || motion==Motion::Idle || motion==Motion::Fidget)
        return start+std::fmod(float(tick)*80.f,end-start);
    float fraction=motion==Motion::Run?float(tick%24)/24:std::min(1.f,tick/14.f);
    return start+(end-start)*fraction;
}
static std::array<float,4> interpolate(const std::vector<Key>& keys,float t,bool quaternion){
    if(keys.empty()) throw std::runtime_error("Missing animation keys");
    auto next=std::upper_bound(keys.begin(),keys.end(),t,[](float time,const Key& k){return time<k.time;});
    if(next==keys.begin()) return next->value;
    if(next==keys.end()) return keys.back().value;
    const auto& a=next[-1];const auto& b=*next;
    float u=(t-a.time)/(b.time-a.time),dot=0,norm=0;
    for(int i=0;i<4;++i) dot+=a.value[i]*b.value[i];
    auto v=a.value;
    for(int i=0;i<4;++i){
        v[i]=(1-u)*v[i]+(quaternion && dot<0?-u:u)*b.value[i];
        norm+=v[i]*v[i];
    }
    if(quaternion && norm>0) for(auto& f:v) f/=std::sqrt(norm);
    return v;
}
Matrix Track::sample(float time) const {
    auto p=interpolate(position,time,false);
    if(rotation.empty()) return pose(p[0],p[1],p[2]);
    auto q=interpolate(rotation,time,true);
    return pose(p[0],p[1],p[2],2*std::acos(std::clamp(q[0],-1.f,1.f)),q[1],q[2],q[3]);
}
}
