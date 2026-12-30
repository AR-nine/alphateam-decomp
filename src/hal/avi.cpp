#include "hal/avi.hpp"
#include <cstring>
namespace hal {
namespace {
bool scan(std::istream& f,Avi& a,unsigned p,unsigned end,unsigned depth,bool movie,bool& iv50){
    if(depth>6) return false;
    while(p<end){
        uint8_t h[16];
        f.seekg(p);
        if(end-p<8 || !f.read(reinterpret_cast<char*>(h),8)) return false;
        p+=8;
        unsigned n=word(h+4);
        if(n>end-p) return false;
        auto tag=[&](const char* key){return !std::memcmp(h,key,4);};
        if(tag("LIST")){
            if(n<4 || !f.read(reinterpret_cast<char*>(h),4) ||
                !scan(f,a,p+4,p+n,depth+1,movie || tag("movi"),iv50)) return false;
        }else if(tag("strf") && n>=16){
            if(!f.read(reinterpret_cast<char*>(h),16)) return false;
            if(word(h)==0x20001 && word(h+4)==22050 && word(h+8)==88200 && word(h+12)==0x100004){
                a.pcm.assign(h,h+16);
                a.pcm.resize(18);
            }
        }else if(tag("strh") && n>=28){
            uint8_t stream[28];
            if(!f.read(reinterpret_cast<char*>(stream),28)) return false;
            if(!std::memcmp(stream,"vidsIV50",8) && word(stream+20)==1 && word(stream+24)==15) iv50=true;
        }else if(movie && tag("00dc")){
            if(!n || n>2000000 || a.frames.size()>=2000) return false;
            a.frames.push_back({p,n});
        }else if(movie && tag("01wb")){
            size_t old=a.pcm.size();
            if(!old || old+n>12000000 || n%4) return false;
            a.pcm.resize(old+n);
            if(!f.read(reinterpret_cast<char*>(a.pcm.data()+old),n)) return false;
        }
        p+=n+(n&1);
    }
    return p==end;
}
}
bool Avi::index(std::istream& f){
    frames.clear();pcm.clear();
    uint8_t h[12];
    f.seekg(0);
    if(!f.read(reinterpret_cast<char*>(h),12) || std::memcmp(h,"RIFF",4) || std::memcmp(h+8,"AVI ",4)) return false;
    auto size=word(h+4);
    f.seekg(0,std::ios::end);
    bool iv50=false;
    return size>=4 && size<100000000 && f.tellg()>=std::streamoff(size+8) &&
        scan(f,*this,12,size+8,0,false,iv50) && iv50 && !frames.empty() && pcm.size()==18+frames.size()*5880;
}
}
