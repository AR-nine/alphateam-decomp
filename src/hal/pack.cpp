#include "hal/hal.hpp"
namespace hal {
uint32_t word(const uint8_t* p) {
    return p[0] | p[1]<<8 | p[2]<<16 | uint32_t(p[3])<<24;
}
static int lower(int c){return c>='A' && c<='Z'? c+32:c;}
bool equal(Bytes a,const char* b){
    for(uint32_t i=0;i<a.size;++i)
        if(!b[i] || lower(a.data[i])!=lower(b[i])) return false;
    return !b[a.size];
}
static bool scan(Bytes b,const char* name,Bytes& found,Visit visit,void* context){
    auto p=b.data;
    if(!p || b.size<24 || !equal({p,4},"PACK") || word(p+4)!=b.size || word(p+8)) return {};
    uint32_t end=word(p+12),count=word(p+16),i=20,next=end;
    if(end>b.size || end<24) return {};
    while(count--){
        uint32_t start=i;
        while(i<end && p[i]) ++i;
        if(end-i<21 || i==start) return {};
        uint32_t off=word(p+i+5),len=word(p+i+9);
        if(off || len){
            if(off!=next || len>b.size-off) return {};
            next+=len;
            if(visit) visit({p+start,i-start},context);
            if(name && equal({p+start,i-start},name)){
                if(found) return {};
                found={p+off,len};
            }
        }
        i+=21;
    }
    return i==end-4 && next==b.size;
}
bool listMembers(Bytes b,Visit visit,void* context){
    Bytes unused{};
    return scan(b,nullptr,unused,visit,context);
}
Bytes member(Bytes b,const char* name){
    Bytes found{};
    return scan(b,name,found,nullptr,nullptr)?found:Bytes{};
}
}
