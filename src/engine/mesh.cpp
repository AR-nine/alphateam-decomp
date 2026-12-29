#include "engine/mesh.hpp"
namespace engine {
static unsigned small(const uint8_t* p){ return p[0]+256u*p[1]; }
unsigned scan(hal::Bytes b,Visitor visit,void* context){
    using hal::word;
    auto p=b.data;
    if(!p || b.size<22 || !hal::equal({p,11},"Dweezil 23\n") ||
       !hal::equal({p+b.size-11,11},"End Of File")) return 0;
    unsigned total=0;
    for(uint32_t i=11;i<=b.size-14;++i){
        if(p[i]!=10 || word(p+i)!=10 || !hal::equal({p+i+4,10},"NiTriShape")) continue;
        uint32_t at=i+14;
        auto take=[&](uint32_t size)->const uint8_t* {
            if(size>b.size-at) return nullptr;
            auto result=p+at;
            at+=size;
            return result;
        };
        auto prefix=take(77);
        if(!prefix || !take(word(prefix+4))) return 0;
        auto props=take(4);
        if(!props || word(props)>65535 || !take(4*word(props)+8)) return 0;
        auto header=take(6);
        if(!header || !word(header+2)) return 0;
        unsigned v=small(header);
        auto xyz=take(12*v);
        if(!xyz || !v) return 0;
        for(unsigned j=0;j<3*v;++j)
            if((word(xyz+4*j)&0x7f800000)==0x7f800000) return 0;
        auto normals=take(4);
        if(!normals || (word(normals) && !take(12*v)) || !take(16)) return 0;
        auto info=take(8);
        if(!info) return 0;
        unsigned t=small(info),uv=small(info+2);
        if(!t || uv>2 || !take(12*uv*v)) return 0;
        auto colors=take(4);
        if(!colors || (word(colors) && !take(16*v))) return 0;
        auto planes=take(4);
        if(!planes || (word(planes) && !take(16*t))) return 0;
        auto indices=take(6*t);
        if(!indices) return 0;
        for(unsigned j=0;j<3*t;++j) if(small(indices+2*j)>=v) return 0;
        if(visit) visit({xyz,indices,v,t},context);
        total+=t;
        i=at-1;
    }
    return total;
}
}
