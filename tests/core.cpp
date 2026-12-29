#include "engine/world.hpp"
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
    CHECK(!w.signal("missing") && w.signal("START"));
    w.tick();
    CHECK(!w.solved && w.actors[1].pending);
    w.tick();
    CHECK(w.solved && w.ticks == 2);
    CHECK(w.parse(data) && !w.solved && !w.ticks);
    return 0;
}
