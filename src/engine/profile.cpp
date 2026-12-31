#include "engine/profile.hpp"
#include <algorithm>
#include <sstream>
#include <string_view>
#include <set>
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
    out<<std::boolalpha<<"{\n  \"version\": 2,\n  \"language\": \""<<(russian?"RU":"EN")
       <<"\",\n  \"volume\": "<<volume<<",\n  \"effects\": "<<effects
       <<",\n  \"mute\": "<<mute<<",\n  \"stars\": "<<stars.size()<<",\n  \"completed\": [";
    bool first=true;
    for(const auto& entry:stars){
        if(!first) out<<", ";
        out<<'"'<<entry.first<<'"';
        first=false;
    }
    auto array=[&](const char* key,const auto& a){
        out<<"],\n  \""<<key<<"\": [";
        for(unsigned i=0;i<a.size();++i) out<<(i?", ":"")<<a[i];
    };
    array("options",options.v);
    array("bindings",options.bindings);
    out<<"]\n}\n";
    return out.str();
}
namespace {
// The save schema contains only ASCII keys, level IDs, booleans and small integers.
struct Reader {
    std::string_view input;
    void ws(){input.remove_prefix(std::min(input.size(),input.find_first_not_of(" \n\t\r")));}
    bool take(std::string_view token){
        ws();
        if(input.substr(0,token.size())!=token) return false;
        input.remove_prefix(token.size());
        return true;
    }
    bool string(std::string& s){
        if(!take("\"")) return false;
        auto end=input.find('"');
        if(end==input.npos) return false;
        s=input.substr(0,end);
        input.remove_prefix(end+1);
        return true;
    }
    bool number(int& n){
        ws();
        auto digits=input.find_first_not_of("0123456789");
        if(!digits || digits>3 || (digits>1 && input[0]=='0')) return false;
        n=0;
        for(char c:input.substr(0,digits)) n=n*10+c-'0';
        input.remove_prefix(digits);
        return true;
    }
    bool boolean(bool& v){
        if(take("true")){v=true;return true;}
        if(take("false")){v=false;return true;}
        return false;
    }
};
bool jsonProfile(const std::string& data,Profile& p){
    Reader in{data};
    if(!in.take("{")) return false;
    int total=-1,version=0;
    std::set<std::string> keys;
    do {
        std::string key,value;
        if(!in.string(key) || !keys.insert(key).second || !in.take(":")) return false;
        if(key=="version"){if(!in.number(version) || version!=2) return false;}
        else if(key=="language"){
            if(!in.string(value) || (value!="RU" && value!="EN")) return false;
            p.russian=value=="RU";
        }else if(key=="volume"){if(!in.number(p.volume) || p.volume>100) return false;}
        else if(key=="effects"){if(!in.boolean(p.effects)) return false;}
        else if(key=="mute"){if(!in.boolean(p.mute)) return false;}
        else if(key=="stars"){if(!in.number(total) || total>51) return false;}
        else if(key=="options" || key=="bindings"){
            auto array=[&](auto& a){
                if(!in.take("[")) return false;
                for(unsigned i=0;i<a.size();++i){
                    // Profiles written before the FPS controls have 16 options.
                    if(key=="options" && i==hal::ShowFps && in.take("]")) return true;
                    if((i && !in.take(",")) || !in.number(a[i])) return false;
                }
                return in.take("]");
            };
            if(!(key=="options"?array(p.options.v):array(p.options.bindings)) || !p.options.valid()) return false;
        }
        else if(key=="completed"){
            if(!in.take("[")) return false;
            if(!in.take("]")){
                do {
                    if(!in.string(value) || !p.award(value)) return false;
                }while(in.take(","));
                if(!in.take("]")) return false;
            }
        }else return false;
    }while(in.take(","));
    if(!in.take("}")) return false;
    in.ws();
    return in.input.empty() && keys.size()==7+keys.count("options")+keys.count("bindings") && int(p.stars.size())==total;
}
}
bool Profile::decode(const std::string& data){
    Profile next;
    if(!jsonProfile(data,next)) return false;
    *this=std::move(next);
    return true;
}
bool Profile::legacy(const std::string& data){
    Profile next;
    std::istringstream in(data);
    std::string magic;
    unsigned version,n;
    if(!(in>>magic>>version>>next.russian>>next.volume>>next.effects>>next.mute>>n) ||
       magic!="ALPHA" || version!=1 || next.volume<0 || next.volume>100 || n>51) return false;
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
