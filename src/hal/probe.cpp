#include "engine/world.hpp"
#include "engine/mesh.hpp"
// Host supplies a read-only memory image of Etc.pac for this embedded test.
namespace {
engine::World world;
class Memory final : public hal::IFileSystem {
public:
    hal::Bytes data;
    hal::Bytes read(const char* name) override {
        return hal::equal({reinterpret_cast<const uint8_t*>(name),7},"etc.pac") ? data : hal::Bytes{};
    }
};
}
extern "C" unsigned probe(const uint8_t* data,unsigned size){
    if(data && size && *data=='D') return engine::scan({data,size});
    if(data){
        Memory fs;
        fs.data={data,size};
        engine::Resources assets{fs};
        auto level=assets.get("EtC.PAC","m1010.puz");
        if(!world.parse(level) || !world.signal("panel")) return 0;
    } else world.tick();
    return world.count | (world.solved?32768u:0u) | (world.ticks<<16);
}
