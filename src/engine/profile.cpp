#include "engine/profile.hpp"
#include <algorithm>
#include <sstream>
namespace engine {
bool Profile::campaign(const std::string& name){
    return name.size()==9 && name[0]=='M' && name[1]>='1' && name[1]<='4' &&
        name.find_first_not_of("0123456789",2)==5 && name.substr(5)==".PUZ";
}
bool Profile::award(const std::string& mission){
    return campaign(mission) && stars.emplace(mission,1).second;
}
std::string Profile::encode() const {
    std::ostringstream out;
    out<<"ALPHA 1 "<<russian<<' '<<volume<<' '<<effects<<' '<<mute<<' '<<stars.size()<<'\n';
    for(auto& [name,count]:stars) out<<name<<' '<<count<<'\n';
    return out.str()+"END\n";
}
bool Profile::decode(const std::string& data){
    Profile next;
    std::istringstream in(data);
    std::string magic;
    unsigned version,n;
    if(!(in>>magic>>version>>next.russian>>next.volume>>next.effects>>next.mute>>n) ||
       magic!="ALPHA" || version!=1 || next.volume<0 || next.volume>100 || n>512) return false;
    for(unsigned i=0;i<n;++i){
        int score;
        std::string id;
        if(!(in>>id>>score) || !campaign(id) || score!=1 || !next.stars.emplace(id,score).second) return false;
    }
    if(!(in>>magic) || magic!="END" || (in>>magic)) return false;
    *this=std::move(next);
    return true;
}
std::string successor(const std::vector<std::string>& levels,std::string name){
    if(name.find("_SOLVED.PUZ")==5) name=name.substr(0,5)+".PUZ";
    std::string result;
    for(auto& id:levels){
        bool training=id.size()==9 && id.substr(0,2)=="M0" && id.substr(5)==".PUZ";
        if((training || Profile::campaign(id)) && id>name && (result.empty() || id<result)) result=id;
    }
    return result.empty()?"MM.PUZ":result;
}
// Original ARIAL.DDF uses a byte-indexed Cyrillic page.
std::string cp1251(const std::string& text){
    std::string result;
    for(size_t i=0;i<text.size();++i){
        unsigned char c=text[i];
        if(c<128) result+=char(c);
        else if((c==208 || c==209) && i+1<text.size()){
            unsigned code=((c&31)<<6)|(text[++i]&63);
            result+=char(code==1025?168:code==1105?184:code>=1040 && code<=1103?code-848:'?');
        }else result+='?';
    }
    return result;
}
}
