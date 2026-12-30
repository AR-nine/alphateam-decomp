#include "engine/scene.hpp"
#include <stdexcept>
#include "engine/mesh.hpp"
#include <array>
#include <cstdio>
#include <cstring>

#define CHECK(expr) do { if (!(expr)) { \
    std::fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #expr); return 1; \
} } while (false)

int main() {
    // In-memory fixture with one three-byte member. No disc files required.
    std::array<uint8_t, 49> pack{};
    std::memcpy(pack.data(), "PACK", 4);
    pack[4] = pack.size();
    pack[12] = 46;
    pack[16] = 1;
    pack[20] = 'X';
    pack[26] = 46;
    pack[30] = 3;
    std::memcpy(pack.data() + 46, "abc", 3);
    const hal::Bytes archive{pack.data(), uint32_t(pack.size())};
    auto payload = hal::member(archive, "x");
    CHECK(payload.size == 3 && hal::equal(payload, "abc"));
    CHECK(!hal::member(archive, "absent"));
    CHECK(!hal::member({pack.data(), 48}, "X"));
    pack[30] = 4;
    CHECK(!hal::member(archive, "X"));
    CHECK(!engine::scan(archive));

    const char puzzle[] =
        "PUZVER 1\r\n"
        "A;switch;-8;2;0;0;0;0;1;S;Tagname;start;S;Activate;end;\r\n"
        "B;exit;8;0;0;0;0;0;1;S;Tagname;end;S;Goal;yes;\r\n--\r\n";
    engine::World w{};
    const hal::Bytes data{reinterpret_cast<const uint8_t*>(puzzle), sizeof puzzle - 1};
    CHECK(!w.parse({}));
    CHECK(w.parse(data) && w.count == 2 && w.actors[0].x == -8);
    engine::Instance actor(w.actors[0]);
    CHECK(actor.visible && actor.matrix()[12]==-8 && actor.matrix()[13]==2);
    actor.angle=1.57079633f;
    auto facing=actor.matrix();
    CHECK(facing[1]<-.9999f && facing[4]>.9999f);
    CHECK(!w.signal("missing") && w.signal("START"));
    w.tick();
    CHECK(!w.solved && w.actors[1].pending);
    w.tick();
    CHECK(w.solved && w.ticks == 2);
    CHECK(w.parse(data) && !w.solved && !w.ticks);
    std::array<uint8_t,26> tga{};
    tga[2]=2; tga[12]=2; tga[14]=1; tga[16]=32;
    tga[18]=255; tga[20]=255; tga[21]=255;
    tga[22]=11; tga[23]=22; tga[24]=33; tga[25]=64;
    auto image=hal::decodeTga({tga.data(),26});
    CHECK(image.rgba[3]==0 && image.rgba[4]==33 && image.rgba[7]==64);
    CHECK(hal::decodeTga({tga.data(),26},-1).rgba[3]==255);
    bool truncated=false;
    try { hal::decodeTga({tga.data(),25}); }
    catch(const std::runtime_error&) { truncated=true; }
    CHECK(truncated);
    return 0;
}
