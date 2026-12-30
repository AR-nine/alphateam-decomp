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
    source=puz;
    ticks=count=training=0;
    solved=false;
    if(!puz) return false;
    auto line=[&](){
        Bytes b=field(puz,10);
        if(b.size && b.data[b.size-1]==13) --b.size;
        while(b.size && (*b.data==9 || *b.data==32)){++b.data;--b.size;}
        return b;
    };
    if(!equal(line(),"PUZVER 1")) return false;
    bool options=false;
    unsigned parent=512;
    while(puz){
        Bytes row=line();
        if(equal(row,"--")){options=true;continue;}
        if(row.size>=7 && hal::equal({row.data,7},"Option ")){
            if(equal(field(row,';'),"option Training")){
                auto id=coordinate(row);
                if(id>=1 && id<=4) training=id;
            }
            continue;
        }
        if(options) continue;
        auto take=[&](){return field(row,';');};
        Bytes kind=take();
        if(!row || equal(kind,"Camera")) continue;
        bool nested=kind.size && kind.data[0]==':';
        if(nested){
            field(kind,':');
            field(kind,':');
            if(!kind) return false;
        }
        if(count==512) return false;
        Actor& a=actors[count++];
        a={};
        a.kind=kind;
        a.parent=nested?parent:512;
        if(!nested) parent=count-1;
        a.required=1;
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
            if(equal(key,"Number") && coordinate(value)>0) a.required=coordinate(value);
            if(equal(key,"On") || equal(key,"BeltSpeed")) a.on=coordinate(value)!=0;
            if(equal(key,"Momentum")){
                for(unsigned j=0;j<value.size;++j)
                    if(value.data[j]>='1' && value.data[j]<='9') a.mobile=true;
            }
            if(equal(key,"Orientation")) a.negative=equal(value,"neg");
            if(!equal(type,"S")) continue;
            if(equal(key,"Solver")) a.solver=true;
            if(equal(key,"ElectricSource")) a.outputs|=Actor::Power;
            if(equal(key,"ElectricSink")) a.inputs|=Actor::Power;
            if(equal(key,"BeltSource") || equal(key,"BeltSinkSource")) a.outputs|=Actor::Belt;
            if(equal(key,"BeltSink") || equal(key,"BeltSinkSource")) a.inputs|=Actor::Belt;
            if(equal(key,"RopeSource") || equal(key,"RopeEnd")) a.outputs|=Actor::Rope;
            if(equal(key,"RopeSink") || equal(key,"RopeEnd")) a.inputs|=Actor::Rope;
            if(equal(key,"RopeThrough")) a.pulley=true;
            if(equal(key,"Act")) a.route=value;
            if(equal(key,"DriveActor")) a.driver=value;
            if(equal(key,"Actor1")) a.ends[0]=field(value,'-');
            if(equal(key,"Actor2") || equal(key,"Actor0")) a.ends[1]=field(value,'-');
            if(equal(key,"Activate")) a.target=value;
            if(equal(key,"Tagname")) a.tag=value;
            if(equal(key,"Goal")) a.goal=true;
        }
    }
    wire(*this);
    unsigned mobile=count;
    for(unsigned i=0;i<count;++i){
        if(actors[i].solver) return true;
        if(actors[i].mobile){
            if(mobile!=count) return true;
            mobile=i;
        }
    }
    if(mobile<count) actors[mobile].solver=true;
    return count!=0;
}
bool World::signal(const char* tag){
    bool hit=false;
    for(uint32_t i=0;i<count;++i)
        if(!actors[i].stored && actors[i].tag && equal(actors[i].tag,tag)) hit=actors[i].pending=true;
    return hit;
}
static bool match(Bytes a,Bytes b){
    if(!a || a.size!=b.size) return false;
    for(unsigned i=0;i<a.size;++i){
        auto fold=[](int x){return x>='A' && x<='Z'?x+32:x;};
        if(fold(a.data[i])!=fold(b.data[i])) return false;
    }
    return true;
}
void World::wire(const World& plan){
    linkCount=0;
    auto index=[&](Bytes name){
        for(unsigned i=0;i<count;++i) if(match(actors[i].name,name)) return i;
        return count;
    };
    for(unsigned i=0;i<plan.count && linkCount<128;++i){
        const auto& c=plan.actors[i];
        Link link{};
        link.rope=equal(c.kind,"CU0003");
        link.belt=equal(c.kind,"CU0001");
        if(!link.rope && !link.belt && !equal(c.kind,"CU0002")) continue;
        link.initial=c.on;
        if(link.rope && c.route){
            auto route=c.route;
            while(route && link.size<12){
                auto port=field(route,',');
                link.path[link.size++]=index(field(port,'-'));
            }
            if(route) continue;
        } else {
            unsigned source=match(c.driver,c.ends[0])?0:1;
            link.path[0]=index(c.ends[source]);
            link.path[1]=index(c.ends[1-source]);
            link.size=2;
        }
        bool valid=link.size>=2;
        for(unsigned j=0;j<link.size;++j) if(link.path[j]==count) valid=false;
        if(valid) links[linkCount++]=link;
    }
}
void World::tick(){
    ++ticks;
    for(uint32_t i=0;i<count;++i){
        Actor& a=actors[i];
        if(a.stored) continue;
        if(a.active) ++a.age;
        if(a.on && !a.active) a.pending=true;
        if(a.pending){ a.active=true; a.pending=false; solved|=a.goal; }
    }
    for(uint32_t i=0;i<count;++i){
        Actor& a=actors[i];
        if(a.stored || !a.active || a.age) continue;
        for(uint32_t j=0;j<count;++j){
            Actor& b=actors[j];
            if(b.stored || b.active) continue;
            if(match(a.target,b.tag) && ++b.received>=(b.goal?b.required:1)) b.pending=true;
        }
    }
    // Each connection advances at most one segment per tick. A stored pulley breaks the rope.
    for(unsigned i=0;i<linkCount;++i){
        auto& l=links[i];
        auto& source=actors[l.path[0]];
        if(l.progress==l.size || (!source.active && !l.initial)) continue;
        bool broken=false;
        for(unsigned j=0;j<l.size;++j) broken|=actors[l.path[j]].stored;
        if(broken) continue;
        if(!l.progress){
            l.progress=1;
            l.speed=source.negative?-1:1;
            for(unsigned j=0;j<linkCount;++j){
                auto& prior=links[j];
                if(prior.progress==prior.size && prior.path[prior.size-1]==l.path[0])
                    l.speed*=prior.speed;
            }
            if(l.belt) l.delay=1;
        }
        if(l.delay){--l.delay;continue;}
        auto& dest=actors[l.path[l.progress++]];
        if(!dest.active) dest.pending=true;
        if(l.rope && l.progress<l.size){
            if(dest.negative) l.speed=-l.speed;
            l.delay=1;
        }
    }
}
}
