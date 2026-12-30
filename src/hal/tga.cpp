#include "hal/render.hpp"
#include <stdexcept>
namespace hal {
Image decodeTga(Bytes b,int key){
    auto p=b.data;
    if(!p || b.size<18 || p[1]>1 || (p[17]&192))
        throw std::runtime_error("Invalid TGA header");
    if(p[1]){
        unsigned colors=p[5]+256u*p[6],offset=18+p[0];
        unsigned w=p[12]+256u*p[13],h=p[14]+256u*p[15];
        if(p[2]!=1 || p[3] || p[4] || p[7]!=32 || p[16]!=8 || p[17]!=32 ||
           !w || !h || w>4096 || h>4096 || offset+4*colors+w*h>b.size)
            throw std::runtime_error("Invalid indexed TGA");
        Image result{w,h,std::vector<uint8_t>(4*w*h)};
        for(unsigned i=0;i<w*h;++i){
            auto index=p[offset+4*colors+i];
            if(index>=colors) throw std::runtime_error("TGA palette index");
            auto color=p+offset+4*index;
            for(int c=0;c<4;++c) result.rgba[4*i+c]=color[c==3?3:2-c];
        }
        return result;
    }
    const unsigned w=p[12]+256u*p[13], h=p[14]+256u*p[15];
    const unsigned stride=p[16]/8;
    bool gray=p[2]==3, rle=p[2]==10;
    if(!w || !h || w>4096 || h>4096 ||
       !(gray ? p[16]==8 : (rle || p[2]==2) && (p[16]==24 || p[16]==32)))
        throw std::runtime_error("Unsupported TGA encoding");
    Image result{w,h,std::vector<uint8_t>(4*w*h)};
    unsigned at=18+p[0];
    auto read=[&](){
        if(at>=b.size) throw std::runtime_error("Truncated TGA");
        return p[at++];
    };
    for(unsigned i=0;i<w*h;){
        unsigned header=rle?read():0, count=(header&127)+1;
        if(count>w*h-i) throw std::runtime_error("TGA packet too large");
        int r=0,g=0,blue=0,a=255;
        for(unsigned j=0;j<count;++j,++i){
            if(!j || !(header&128)){
                blue=read();
                g=gray?blue:read();
                r=gray?blue:read();
                a=stride==4?read():255;
                if(((r<<16)|(g<<8)|blue)==key) a=0;
            }
            // Canonical row zero is the top of the image.
            unsigned x=(p[17]&16)?w-1-i%w:i%w;
            unsigned y=(p[17]&32)?i/w:h-1-i/w;
            auto dest=result.rgba.data()+4*(y*w+x);
            dest[0]=r; dest[1]=g; dest[2]=blue; dest[3]=a;
        }
    }
    return result;
}
}
