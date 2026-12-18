#include <cassert>
#include "WiiCloud.hpp"
#include "WiiCloudData.hpp"

using namespace wii_cloud;

int main() {
    static_assert(sizeof(blocks) / sizeof(*blocks) == 10);
    static_assert(sizeof(pose) / sizeof(*pose) == 60);
    static_assert(sizeof(parts) / sizeof(*parts) == 2);
    static_assert(Block{0,0,0,0}.lifetime() == 0);
    static_assert(Block{0,0,15,0}.height() == 15);
    for (int i = 0; i < 10; ++i) {
        const auto& b = blocks[i];
        assert(b.zone == (i >= 6));
        assert(b.settings == (i >= 6 ? 0x22 : 0x14));
        assert(b.lifetime() == (i >= 6 ? 1200 : 600));
        assert(b.nativeSettings() == (i >= 6 ? 0x220000 : 0x410000));
        assert(b.centerX() == b.x + 8.f);
        assert(b.centerY() == -b.y - 4.f);
        assert(b.bottom() == b.centerY() - 12.f);
    }
    Trigger t{};
    assert(!t.request());
    t.hit();
    assert(t.request());
    t.start(false);
    assert(t.phase == Trigger::Ready);
    t.hit();
    t.hit();
    t.start(true);
    for(int i = 0; i < 4; ++i) {
        t.hit();
        assert(!t.request() && t.phase == Trigger::Opening);
        assert(t.scale() == 1.5f - i * .05f);
        t.step();
    }
    t.hit();
    assert(t.phase == Trigger::Spent && !t.request());
}
