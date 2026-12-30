#include "engine/world.hpp"
namespace engine {
static Bytes field(Bytes& b,int sep){
    uint32_t i=0;
    while(i<b.size && b.data[i]!=sep) ++i;
    Bytes part{b.data,i};
    if(i<b.size) ++i;
    b.data+=i;
    b.size-=i;
    return part;
}
static int coordinate(Bytes b){
    bool neg=b.size && *b.data=='-';
    int v=0;
    for(uint32_t j=neg;j<b.size;++j){
        int digit=b.data[j]-'0';
        if(digit<0 || digit>9 || v>=1000000) break;
        v=v*10+digit;
    }
    return neg?-v:v;
}
bool World::parse(Bytes puz){
    ticks=count=0;
    solved=false;
    if(!puz) return false;
    auto line=[&](){
        Bytes b=field(puz,10);
        if(b.size && b.data[b.size-1]==13) --b.size;
        while(b.size && (*b.data==9 || *b.data==32)){++b.data;--b.size;}
        return b;
    };
    if(!equal(line(),"PUZVER 1")) return false;
    while(puz){
        Bytes row=line();
        if(equal(row,"--")) break;
        auto take=[&](){return field(row,';');};
        Bytes kind=take();
        if(!row || equal(kind,"Camera")) continue;
        if(count==512) return false;
        Actor& a=actors[count++];
        a.kind=kind;
        a.name=take();
        a.tag=a.target={};
        a.pending=a.active=a.goal=a.locked=false;
        a.age=0;
        a.invisible=false;
        for(auto& value:a.transform){
            value=take();
            if(!value) return false;
        }
        a.x=coordinate(a.transform[0]);
        a.y=coordinate(a.transform[1]);
        a.z=coordinate(a.transform[2]);
        while(row){
            auto type=take(),key=take(),value=take();
            if(equal(type,"I") && equal(key,"Locked")) a.locked=coordinate(value)!=0;
            if(equal(type,"I") && equal(key,"Invisible")) a.invisible=coordinate(value)!=0;
            if(!equal(type,"S")) continue;
            if(equal(key,"Activate")) a.target=value;
            if(equal(key,"Tagname")) a.tag=value;
            if(equal(key,"Goal")) a.goal=true;
        }
    }
    return count!=0;
}
bool World::signal(const char* tag){
    bool hit=false;
    for(uint32_t i=0;i<count;++i)
        if(actors[i].tag && equal(actors[i].tag,tag)) hit=actors[i].pending=true;
    return hit;
}
void World::tick(){
    ++ticks;
    for(uint32_t i=0;i<count;++i){
        Actor& a=actors[i];
        if(a.active) ++a.age;
        if(a.pending){ a.active=true; a.pending=false; solved|=a.goal; }
    }
    for(uint32_t i=0;i<count;++i){
        Actor& a=actors[i];
        if(!a.active || a.age || !a.target) continue;
        for(uint32_t j=0;j<count;++j){
            Actor& b=actors[j];
            if(b.active || a.target.size!=b.tag.size) continue;
            uint32_t k=0;
            while(k<b.tag.size && b.tag.data[k]==a.target.data[k]) ++k;
            if(k==b.tag.size) b.pending=true;
        }
    }
}
}
