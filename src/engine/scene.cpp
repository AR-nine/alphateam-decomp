#include "engine/scene.hpp"
#include <algorithm>
#include <memory>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <unordered_map>
namespace engine {
Matrix multiply(const Matrix& a,const Matrix& b){
    Matrix result{};
    for(int i=0;i<4;++i) for(int j=0;j<4;++j) for(int k=0;k<4;++k)
        result[i+4*j]+=a[i+4*k]*b[k+4*j];
    return result;
}
Matrix pose(float x,float y,float z,float angle,float a,float b,float c){
    float len=std::sqrt(a*a+b*b+c*c);
    if(len<1e-6f){angle=0;len=1;}
    a/=len;b/=len;c/=len;
    float co=std::cos(angle),s=std::sin(angle),t=1-co;
    return {co+a*a*t,a*b*t+c*s,a*c*t-b*s,0,
            a*b*t-c*s,co+b*b*t,b*c*t+a*s,0,
            a*c*t+b*s,b*c*t-a*s,co+c*c*t,0,x,y,z,1};
}
Instance::Instance(const Actor& actor):
    kind(reinterpret_cast<const char*>(actor.kind.data),actor.kind.size),
    visible(!actor.invisible){
    auto number=[&](int index){
        auto field=actor.transform[index];
        std::string text(reinterpret_cast<const char*>(field.data),field.size);
        size_t used=0;
        float value=std::stof(text,&used);
        if(used!=text.size() || !std::isfinite(value)) throw std::runtime_error("Invalid PUZ transform");
        return value;
    };
    x=number(0); y=number(1); z=number(2);
    angle=number(3); ax=number(4); ay=number(5); az=number(6);
}
Matrix camera(float x,float y,float zoom){
    float w=zoom/980,h=w*1.6f;
    auto view=Matrix{w,0,0,0, 0,h*.69f,.724f/1750,0, 0,h*.724f,-.69f/1750,0,x,y,-.62f,1};
    return multiply(view,pose(0,0,0,-.185f));
}
namespace {
struct Reader {
    Bytes data;
    const uint8_t* at(size_t i,size_t n) const {
        if(i>data.size || n>data.size-i) throw std::runtime_error("FIN bounds");
        return data.data+i;
    }
    unsigned u(size_t i) const {return hal::word(at(i,4));}
    unsigned half(size_t i) const {auto p=at(i,2);return p[0]+256u*p[1];}
    float f(size_t i) const {
        auto bits=u(i);
        float v;
        std::memcpy(&v,&bits,4);
        if(!std::isfinite(v)) throw std::runtime_error("Invalid FIN float "+std::to_string(i));
        return v;
    }
    std::string str(size_t i,size_t n) const {
        return std::string(reinterpret_cast<const char*>(at(i,n)),n);
    }
};
struct Node {
    size_t start;
    std::string type;
    unsigned parent=0;
    bool low=false;
};
struct Surface {
    std::string base,light;
    float r=1,g=1,b=1,a=1;
};
struct Graph {
    Reader r;
    std::unordered_map<unsigned,Node> nodes;
    std::vector<unsigned> meshes;
    std::unordered_map<unsigned,std::string> images;
    std::map<unsigned,std::string> refs;
    static bool shape(const std::string& k){
        return k=="NiTriShape" || k=="Ni3dsSkin" || k=="NiEnvMappedTriShape";
    }
    static bool group(const std::string& k){
        return k=="NiNode" || k=="NiLODNode" || k=="NiBillboardNode" ||
               k=="Ni3dsAnimationNode" || k=="Ni3dsBone" || k=="DDUnit" || k=="DDEnv";
    }
    std::vector<Platform> floors;
    size_t bounds(size_t pos,unsigned depth=0){
        if(depth>32) throw std::runtime_error("Too many nested collision groups");
        unsigned type=r.u(pos);pos+=4;
        if(type==4 || type==6){
            unsigned count=r.u(pos);pos+=4;
            if(count>4096) throw std::runtime_error("Invalid collision group");
            for(unsigned i=0;i<count;++i) pos=bounds(pos,depth+1);
            return pos;
        }
        if(type==5){r.at(pos,16);return pos+16;}
        if(type==0 || type==2){
            size_t length=type==0?17:29;
            r.at(pos,length);return pos+length;
        }
        if(type!=1) throw std::runtime_error("Unknown DDEnv collision record");
        r.at(pos,61);
        // Center, three basis vectors, half extents and one flag byte.
        float up=std::abs(r.f(pos+44));
        float top=r.f(pos+8)+up*r.f(pos+56);
        float level=36*std::round(top/36);
        if(up>.9999f && std::abs(level-top)<1.f){
            floors.push_back({r.f(pos),r.f(pos+4),level,r.f(pos+12),r.f(pos+16),
                              r.f(pos+24),r.f(pos+28),r.f(pos+48),r.f(pos+52)});
        }
        return pos+61;
    }
    explicit Graph(Bytes b):r{b}{
        if(!b || r.str(0,11)!="Dweezil 23\n" || r.str(b.size-11,11)!="End Of File")
            throw std::runtime_error("Unknown FIN version");
        for(size_t i=11;i+12<=b.size;++i){
            if(b.data[i]<4 || b.data[i]>32 || b.data[i+1] ||
               (b.data[i+4]!='N' && b.data[i+4]!='D')) continue;
            unsigned len=r.u(i);
            if(len>32 || i+len+8>b.size) continue;
            std::string k=r.str(i+4,len);
            if(!shape(k) && !group(k) && k!="NiImage" && k!="NiTextureProperty" &&
               k!="NiMultiTextureProperty" && k!="NiFlipTextures" && k!="NiMaterialProperty") continue;
            size_t j=i+4+len;
            unsigned id=r.u(j);
            nodes.emplace(id,Node{j,k});
            if(shape(k)) meshes.push_back(id);
            if(k=="NiImage" && *r.at(j+12,1)){
                auto name=r.str(j+17,r.u(j+13));
                for(char& c:name) if(c>='a' && c<='z') c-=32;
                images[id]=name;
            }
        }
        for(auto& entry:nodes){
            auto& n=entry.second;
            auto j=n.start;
            if(group(n.type)){
                size_t pos=j+77+r.u(j+4);
                size_t tail=pos+12+4ull*r.u(pos);
                // A non-null collision bound precedes the child array.
                if(n.type=="DDEnv" && r.u(tail-4)) tail=bounds(tail);
                else if(r.u(tail-4)){
                    size_t stop=std::min<size_t>(b.size-13,tail+8192);
                    while(tail<stop && !(r.u(tail)==2 && !r.u(tail+4) && *r.at(tail+8,1)==1)) ++tail;
                    if(tail>=stop) continue;
                }
                unsigned count=r.u(tail+9);
                if(count>4096) throw std::runtime_error("Invalid FIN child count");
                for(unsigned i=0;i<count;++i){
                    auto child=nodes.find(r.u(tail+13+4*i));
                    if(child==nodes.end()) continue;
                    child->second.parent=entry.first;
                    child->second.low=n.type=="NiLODNode" && i!=0;
                }
            } else if(n.type=="NiTextureProperty" || n.type=="NiMultiTextureProperty"){
                // Animated texture lists begin with the initial frame.
                size_t off=n.type=="NiMultiTextureProperty"?17:21;
                size_t limit=r.u(j+8)?std::min<size_t>(j+256,b.size-4):j+off+1;
                for(size_t k=j+off;k<limit;++k){
                    auto image=images.find(r.u(k));
                    if(image!=images.end()){refs[entry.first]=image->second;break;}
                }
            }
        }
    }
    std::map<size_t,Track> tracks;
    std::map<Motion,std::pair<float,float>> clips;
    std::map<Motion,std::string> voices;
    float time=-1;
    void readAnimation(){
        std::string_view data(reinterpret_cast<const char*>(r.data.data),r.data.size);
        for(auto [motion,name]:{std::pair{Motion::LoseBalance,"falling"},std::pair{Motion::Fall,"falling_flailing"},
                                std::pair{Motion::Jump,"hop_a"},std::pair{Motion::Zap,"zap"},
                                std::pair{Motion::Land,"landing_good"},std::pair{Motion::Impact,"landing_bad"},
                                std::pair{Motion::ClimbUp,"ladder_up"},std::pair{Motion::ClimbDown,"ladder_down"},
                                std::pair{Motion::Water,"water"},std::pair{Motion::Magma,"magma"},
                                std::pair{Motion::Foliage,"foliage"},std::pair{Motion::Goo,"goo"},
                                std::pair{Motion::Launch,"u0027_launch"},std::pair{Motion::Turbo,"turbo"},
                                std::pair{Motion::Ride,"u0027_at_rest"},
                                std::pair{Motion::Gadget,"u0004_jumping"},std::pair{Motion::Gadget,"u0186_activated"},
                                std::pair{Motion::Gadget,"u0057_activated"},std::pair{Motion::Gadget,"u0201_activated"},
                                std::pair{Motion::Gadget,"u0022_fuse_lit"},std::pair{Motion::Gadget,"u0165_ropecut"},std::pair{Motion::Run,"running"},std::pair{Motion::Press,"lever_pulla"},
                                std::pair{Motion::Explosion,"explodingb"},std::pair{Motion::Explosion,"exploding"},
                                std::pair{Motion::Explosion,"exploding2"},std::pair{Motion::Speak,"speak"},std::pair{Motion::Defeat,"lose"},
                                std::pair{Motion::Walk,"walking"},std::pair{Motion::Idle,"at_rest"},std::pair{Motion::Fidget,"fidget_a"},
                                std::pair{Motion::Fidget,"fidget"},std::pair{Motion::Victory,"victory"},std::pair{Motion::Opening,"opening"}}){
            if(clips.count(motion)) continue;
            auto len=std::strlen(name);
            auto at=data.find(name);
            while(at!=data.npos && (at<4 || r.u(at-4)!=len)) at=data.find(name,at+1);
            if(at==data.npos || at+len+8>data.size()) continue;
            clips[motion]={4800*r.f(at+len),4800*r.f(at+len+4)};
            size_t sound=at+len+8;
            if(sound+5<=data.size() && data[sound]==1){
                unsigned size=r.u(sound+1);
                if(size && size<64 && sound+5+size<=data.size())
                    voices[motion]=std::string(data.substr(sound+5,size))+".DDS";
            }
        }
        // Mechanical FIN nodes can have standalone position keys with a
        // nonzero first timestamp. Match their initial local translation.
        if(clips.count(Motion::Opening)){
            for(size_t i=0;i+40<=data.size();++i){
                unsigned count=r.u(i),kind=r.u(i+4);
                if(count<2 || count>512 || (kind!=1 && kind!=2)) continue;
                size_t stride=kind==1?16:64;
                if(i+8+count*stride>data.size() || r.u(i+8)>0x49000000) continue;
                for(auto& pair:nodes){
                    auto& node=pair.second;
                    if(node.type!="Ni3dsAnimationNode") continue;
                    auto p=node.start+13+r.u(node.start+4);
                    if(std::memcmp(r.at(p,12),r.at(i+12,12),12)) continue;
                    Track t;
                    for(unsigned k=0;k<count;++k){
                        auto j=i+8+k*stride;
                        float stamp=r.f(j);
                        if(!std::isfinite(stamp) || stamp>1e6f || (k && stamp<=t.position.back().time)) break;
                        t.position.push_back({stamp,{r.f(j+4),r.f(j+8),r.f(j+12),0}});
                    }
                    if(t.position.size()==count) tracks.emplace(p,std::move(t));
                }
            }
        }
        if(!clips.count(Motion::Run) && !clips.count(Motion::Walk) && !clips.count(Motion::Idle)) return;
        // Match type-2 rotation and type-1 position arrays by local bind offset.
        // The translation controller is excluded because the simulator owns root motion.
        // Teevee uses TCB records (type 3), Dash uses type 2/1.
        // Read the value at each key and interpolate with the common sampler.
        for(size_t i=0;i+96<data.size();++i){
            if((data[i+4]!=2 && data[i+4]!=3) || r.u(i+4)>3 || r.u(i+8)>0x49000000) continue;
            bool tcb=data[i+4]==3;
            size_t rotationStride=tcb?96:64,positionStride=tcb?76:16;
            unsigned n=r.u(i);
            if(n<2 || n>10000) continue;
            size_t p=i+8+rotationStride*n;
            if(p+24>data.size() || r.u(p+4)!=(tcb?3u:1u) || r.u(p+8)>0x49000000 || r.u(i+8)!=r.u(p+8)) continue;
            unsigned m=r.u(p);
            if(!m || m>10000 || p+8+positionStride*m>data.size()) continue;
            size_t bind=0;
            float best=.0001f;
            for(auto& entry:nodes){
                auto& node=entry.second;
                if(node.type!="Ni3dsBone" && node.type!="Ni3dsAnimationNode") continue;
                auto j=node.start;
                if(r.str(j+8,r.u(j+4))=="translation") continue;
                auto offset=j+13+r.u(j+4);
                float error=0;
                for(unsigned k=0;k<12;k+=4) error+=std::abs(r.f(offset+k)-r.f(p+12+k));
                if(error<best){best=error;bind=offset;}
            }
            if(!bind) continue;
            Track t;
            for(size_t j=i+8;j<p;j+=rotationStride){
                float a=r.f(j+4)*.5f,s=std::sin(a);
                t.rotation.push_back({r.f(j),{std::cos(a),s*r.f(j+8),s*r.f(j+12),s*r.f(j+16)}});
            }
            for(size_t j=p+8;j<p+8+positionStride*m;j+=positionStride)
                t.position.push_back({r.f(j),{r.f(j+4),r.f(j+8),r.f(j+12),0}});
            auto ordered=[](const Key& a,const Key& b){return a.time<b.time;};
            if(std::is_sorted(t.rotation.begin(),t.rotation.end(),ordered) &&
               std::is_sorted(t.position.begin(),t.position.end(),ordered)) tracks.emplace(bind,std::move(t));
            i=p+7+positionStride*m;
        }
    }
    Matrix local(size_t p) const {
        if(time>=0){
            auto track=tracks.find(p);
            if(track!=tracks.end()){
                auto m=track->second.sample(time);
                if(!track->second.rotation.empty()) return m;
                auto bind=pose();
                for(int i=0;i<3;++i) for(int j=0;j<3;++j)
                    bind[i+4*j]=r.f(p+12+4*(i*3+j))*r.f(p+48);
                return multiply(m,bind);
            }
        }
        Matrix m=pose(r.f(p),r.f(p+4),r.f(p+8));
        float scale=r.f(p+48);
        for(int i=0;i<3;++i) for(int j=0;j<3;++j) m[i+4*j]=scale*r.f(p+12+4*(i*3+j));
        return m;
    }
    void material(Surface& s,unsigned id) const {
        auto found=nodes.find(id);
        if(found==nodes.end()) return;
        auto& node=found->second;
        auto p=node.start;
        auto texture=refs.find(id);
        if(texture!=refs.end()){
            if(node.type=="NiMultiTextureProperty") s.light=texture->second;
            else s.base=texture->second;
        } else if(node.type=="NiMaterialProperty" && !r.u(p+8)){
            s.r=r.f(p+25);s.g=r.f(p+29);s.b=r.f(p+33);s.a=r.f(p+65);
        }
    }
    Matrix boneMatrix(unsigned id) const {
        Matrix result=pose();
        unsigned depth=0;
        while(id){
            if(++depth>96) throw std::runtime_error("Cyclic FIN bones");
            const auto& n=nodes.at(id);
            result=multiply(local(n.start+13+r.u(n.start+4)),result);
            id=n.parent;
        }
        return result;
    }
    void bindSkin(size_t p,std::vector<Vertex>& vertices) const {
        std::map<unsigned,Matrix> bones;
        for(auto& v:vertices){
            unsigned count=r.half(p);
            p+=2;
            if(!count || count>64) throw std::runtime_error("Invalid skin weight count");
            float xyz[3]{},total=0;
            for(unsigned j=0;j<count;++j,p+=20){
                float weight=r.f(p);
                auto id=r.u(p+16);
                if(!bones.count(id)) bones.emplace(id,boneMatrix(id));
                const auto& m=bones.at(id);
                for(int row=0;row<3;++row)
                    xyz[row]+=weight*(m[row]*r.f(p+4)+m[row+4]*r.f(p+8)+m[row+8]*r.f(p+12)+m[row+12]);
                total+=weight;
            }
            if(total<=0) throw std::runtime_error("Invalid skin weights");
            v.x=xyz[0]/total; v.y=xyz[1]/total; v.z=xyz[2]/total;
        }
    }
    void append(Model& model,unsigned id) const {
        std::vector<const Node*> chain;
        while(id){
            if(chain.size()>96) throw std::runtime_error("Cyclic FIN scene");
            auto& node=nodes.at(id);
            if(node.low) return;
            chain.push_back(&node);
            id=node.parent;
        }
        Matrix m=pose();
        Surface s;
        bool monitor=false;
        Motion hazard=Motion::Rest;
        size_t a=0;
        for(auto it=chain.rbegin();it!=chain.rend();++it){
            auto j=(*it)->start;
            auto label=r.str(j+8,r.u(j+4));
            monitor|=label=="nonsolid_screen";
            if(label=="nonsolid_water") hazard=Motion::Water;
            if(label=="nonsolid_foliage") hazard=Motion::Foliage;
            if(label=="stars" || label.rfind("LOD_",0)==0) return;
            auto origin=j+13+r.u(j+4);
            m=multiply(m,local(origin));
            size_t props=origin+64;
            auto count=r.u(props);
            if(count>256) throw std::runtime_error("Invalid FIN properties");
            for(unsigned k=0;k<count;++k) material(s,r.u(props+4+k*4));
            a=props+12+4*count;
        }
        unsigned v=r.half(a);
        size_t xyz=a+6,norm=xyz+12*v+4;
        bool normals=r.u(norm-4)!=0;
        size_t z=norm+(normals?12*v:0)+16;
        unsigned faces=r.half(z),uv=r.half(z+2);
        if(!faces || !v || uv>2) throw std::runtime_error("Invalid FIN mesh");
        size_t coords=z+8, colors=coords+uv*12*v+4;
        bool hasColor=r.u(colors-4)!=0;
        size_t planes=colors+(hasColor?16*v:0)+4;
        size_t indices=planes+(r.u(planes-4)?16*faces:0);
        r.at(indices,6*faces);
        // Some exporters leave invalid UVs in unused or generated mapping channels.
        // Preserve the offsets of later arrays and drop only the affected layer.
        auto validUV=[&](unsigned layer){
            if(layer>=uv) return false;
            for(unsigned i=0;i<v;++i){
                size_t point=coords+12*(layer*v+i);
                for(auto offset:{point,point+4})
                    if((r.u(offset)&0x7f800000)==0x7f800000) return false;
            }
            return true;
        };
        bool baseUV=validUV(0),lightUV=validUV(1);
        if(!baseUV) s.base.clear();
        if(!lightUV) s.light.clear();
        if(monitor && s.base.empty()) s.base="@screen";
        auto& batch=model.batches[{s.base,s.light}];
        if(s.base=="LAVALAKE.TGA") hazard=Motion::Magma;
        if(s.base.rfind("GGOO",0)==0) hazard=Motion::Goo;
        if(hazard!=Motion::Rest) batch.hazard=hazard;
        if(monitor) batch.action=1;
        if(s.base=="COMPUTER_PANEL_1.TGA") batch.action=0;
        if(s.base=="COMPUTER_PANEL_2.TGA") batch.action=2;
        if(s.base=="COMPUTER_PANEL_3.TGA") batch.action=3;
        auto& out=batch.vertices;
        std::vector<Vertex> vertices(v);
        for(unsigned i=0;i<v;++i){
            auto transform=[&](size_t offset,int row,bool point){
                return m[row]*r.f(offset)+m[4+row]*r.f(offset+4)+m[8+row]*r.f(offset+8)+(point?m[12+row]:0);
            };
            size_t p=xyz+i*12,q=norm+i*12,t=coords+i*12;
            Vertex vert{transform(p,0,true),transform(p,1,true),transform(p,2,true),
                        0,0,1,0,0,0,0,s.r,s.g,s.b,s.a};
            if(normals){
                vert.nx=transform(q,0,false);vert.ny=transform(q,1,false);vert.nz=transform(q,2,false);
            }
            if(baseUV){vert.u=r.f(t);vert.v=r.f(t+4);}
            if(lightUV){vert.s=r.f(t+12*v);vert.t=r.f(t+12*v+4);}
            if(hasColor){
                auto c=colors+16*i;
                vert.r*=r.f(c);vert.g*=r.f(c+4);vert.b*=r.f(c+8);vert.a*=r.f(c+12);
            }
            vertices[i]=vert;
        }
        if(chain.front()->type=="Ni3dsSkin") bindSkin(indices+6*faces+2,vertices);
        for(unsigned i=0;i<3*faces;++i) out.push_back(vertices.at(r.half(indices+i*2)));
        ++model.shapes;
    }
};
}
Model parseModel(Bytes b){
    auto graph=std::make_shared<Graph>(b);
    Model model;
    model.floors=std::move(graph->floors);
    for(auto id:graph->meshes) graph->append(model,id);
    // The image array belongs to the target property. Preserve repeats,
    // gaps in numbered files and the phase of each FIN controller.
    for(auto& entry:graph->nodes){
        if(entry.second.type!="NiFlipTextures") continue;
        auto i=entry.second.start;
        auto target=graph->nodes.find(graph->r.u(i+28));
        if(target==graph->nodes.end() || target->second.type!="NiTextureProperty") continue;
        auto j=target->second.start;
        size_t first=j+(graph->r.u(j+8)?57:21);
        auto count=graph->r.u(first-4);
        if(count<2 || count>128 || first+count*4>b.size) continue;
        Flip flip{graph->r.f(i+16),graph->r.f(i+20),graph->r.f(i+24),{}};
        if(flip.period<=0 || std::abs(flip.speed)>100) continue;
        for(unsigned k=0;k<count;++k){
            auto image=graph->images.find(graph->r.u(first+4*k));
            if(image==graph->images.end()) break;
            flip.names.push_back(image->second);
        }
        if(flip.names.size()==count){
            auto name=flip.names.front();
            model.flips.emplace(name,std::move(flip));
        }
    }
    graph->readAnimation();
    auto duration=[&](Motion motion){
        auto it=graph->clips.find(motion);
        if(it==graph->clips.end()) return 0u;
        float ticks=(it->second.second-it->second.first)/80;
        return ticks>0 && ticks<1800?unsigned(std::round(ticks)):0u;
    };
    model.explosionTicks=duration(Motion::Explosion);
    if(!graph->tracks.empty()){
        model.voices=graph->voices;
        model.fallTicks=duration(Motion::Fall);
        model.openingTicks=duration(Motion::Opening);
        model.victoryTicks=duration(Motion::Victory);
        std::printf("animation tracks=%zu clips=%zu\n",graph->tracks.size(),graph->clips.size());
        model.animate=[graph](Model& out,Playback playback){
            auto clip=graph->clips.find(playback.motion);
            if(clip==graph->clips.end() && playback.motion!=Motion::Rest){
                clip=graph->clips.find(Motion::Idle);
                playback.motion=Motion::Idle;
            }
            graph->time=clip==graph->clips.end()?-1:playback.sample(clip->second.first,clip->second.second);
            out.shapes=0;
            for(auto& pair:out.batches) pair.second.vertices.clear();
            for(auto id:graph->meshes) graph->append(out,id);
        };
    }
    if(!model.shapes) throw std::runtime_error("Empty FIN");
    return model;
}
unsigned Scene::loadTexture(const std::string& name){
    if(name.empty() || name=="@screen") return 0;
    auto known=textures.find(name);
    if(known!=textures.end()) return known->second;
    for(auto archive:{"Map.pac","LMap.pac","Etc.pac"}){
        if(auto b=assets.get(archive,name.c_str())){
            auto img=hal::decodeTga(b);
            return textures[name]=renderer?renderer->texture(img):0;
        }
    }
    throw std::runtime_error("Missing texture "+name);
}
std::vector<Platform> Scene::platforms(const std::vector<Instance>& list) const {
    std::vector<Platform> floors;
    for(auto& o:list){
        if(o.kind[0]!='E') continue;
        auto model=this->model(o.kind);
        if(!model) continue;
        auto transform=o.matrix();
        for(auto box:model->floors){
            auto rotate=[&](float& x,float& y){
                float old=x;
                x=transform[0]*old+transform[4]*y;
                y=transform[1]*old+transform[5]*y;
            };
            rotate(box.x,box.y);
            rotate(box.ux,box.uy);
            rotate(box.vx,box.vy);
            box.x+=o.x;box.y+=o.y;box.z+=o.z;
            floors.push_back(box);
        }
    }
    return floors;
}
void Scene::load(const std::string& name){
    if(models.count(name)) return;
    auto model=parseModel(assets.get("Fin.pac",(name+".FIN").c_str()));
    size_t faces=0;
    for(auto& [surface,batch]:model.batches){
        batch.base=loadTexture(surface.first);
        auto anim=model.flips.find(surface.first);
        if(anim!=model.flips.end() && renderer)
            for(auto& name:anim->second.names)
                if(assets.get("Map.pac",name.c_str())) loadTexture(name);
        batch.light=loadTexture(surface.second);
        faces+=batch.vertices.size()/3;
        if(renderer) batch.mesh=renderer->geometry(batch.vertices);
    }
    models.emplace(name,std::move(model));
    auto& loaded=models.at(name);
    std::printf("%s shapes=%u triangles=%zu materials=%zu\n",name.c_str(),loaded.shapes,faces,loaded.batches.size());
}
void Scene::draw(const std::string& name,const Matrix& model,float glow,Playback playback){
    auto& asset=models.at(name);
    if(asset.animate && (asset.previous.motion!=playback.motion || asset.previous.tick!=playback.tick)){
        asset.animate(asset,playback);
        for(auto& entry:asset.batches) renderer->update(entry.second.mesh,entry.second.vertices);
        asset.previous=playback;
    }
    // Draw masked leaves after the vine bed, keeping the bed visible
    // through partial coverage at the edges of each leaf.
    for(int pass=0;pass<2;++pass) for(auto& entry:asset.batches){
        auto& tex=entry.first.first;
        bool leaves=tex=="VINE128.TGA";
        if(leaves!=(pass==1)) continue;
        // Explosion planes belong to the destruction event, not the idle mesh.
        if(tex=="EXC001.TGA") continue;
        if(tex=="CRN03.TGA" && asset.openingTicks && playback.motion!=Motion::Opening) continue;
        // The training FINs embed a star shell around the playfield.
        // Its camera-facing hemisphere is closer than every playable mesh.
        bool sky=tex=="STARFIELD.TGA" || tex=="CYGNUSLOOP.TGA";
        bool emissive=tex.rfind("FIR0",0)==0 || tex.rfind("GRILL_GLOW",0)==0 ||
            tex.rfind("CHEV",0)==0 || tex.rfind("CRN0",0)==0 || tex=="LIGHTON.TGA";
        int mode=leaves?5:sky?4:emissive?6:entry.second.hazard==Motion::Magma?2:
            entry.second.hazard==Motion::Water?1:
            (tex=="CLOUDS2.TGA" || tex=="WINDOW.TGA")?3:0;
        if(mode) renderer->surface(mode);
        auto& b=entry.second;
        auto base=b.base;
        auto anim=asset.flips.find(tex);
        if(anim!=asset.flips.end()){
            auto& flip=anim->second;
            auto it=textures.find(flip.names[flip.index(frame,playback.motion)]);
            if(it!=textures.end()) base=it->second;
        }
        renderer->draw(b.mesh,base,b.light,model,hover>=0 && b.action==hover?1.f:glow);
        if(mode) renderer->surface(0);
    }
}
}
