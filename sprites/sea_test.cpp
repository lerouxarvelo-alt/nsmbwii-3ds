#include "WiiSea.hpp"
#include <cassert>
using namespace wii_sea;

struct Roll {
    unsigned i = 0;
    unsigned values[32]{};
    unsigned operator()(unsigned n) {
        assert(i < 32 && values[i] < n);
        return values[i++];
    }
};

int main() {
    static_assert(marked(0x104, 0x59401011, Group), "active school");
    static_assert(marked(0x104, 0x59c00021, Urchin), "active urchin");
    static_assert(!marked(0, 0x59000001, Fish), "no Gold changes");
    static_assert(!marked(0x104, 0x59c00000, Fish), "no alias");
    static_assert(!marked(0x105, 0x59000001, Fish), "other rooms");
    struct Actor { unsigned spriteData2; bool doExecute; };
    Actor parked{0x59c00010 | settled, true};
    assert(grounded(&parked));
    parked.doExecute = false;
    assert(!grounded(&parked));
    parked.doExecute = true;
    parked.spriteData2 = 0x59400010 | settled;
    assert(!grounded(&parked));
    School a{};
    Roll r{0,{2,3,1,0,0,1, 0,1,1,0,1,0}};
    auto random = [&r](unsigned n) { return r(n); };
    const int y[] = {-18,-4,-8,-20};
    const unsigned speed[] = {3,1,1,3};
    for (unsigned k = 0; k < 4; ++k) {
        Child c = a.next(0x59401011 | k << 16,random);
        assert(c.center.x == 8 + int(k) * 28 && c.center.y == y[k]);
        assert(c.speed == speed[k] && c.large == (k == 3));
    }
    assert(r.i == 6);
    for (unsigned k = 0; k < 4; ++k) {
        Child c = a.next(0x59401011 | k << 16,random);
        assert(c.large == (k == 1));
    }
    assert(r.i == 12);

    // Repeated duplicate rolls at count two consume
    // the whole placement budget, then the first speed roll follows.
    School b{};
    unsigned draws = 0;
    auto dup = [&draws](unsigned) { ++draws; return 0u; };
    auto c = b.next(0x59402102,dup);
    assert(draws == 9 && c.large && c.center.x == 8 && c.center.y == -8);
    c = b.next(0x59412102,dup);
    assert(draws == 10 && !c.large && c.center.x == 24 && c.center.y == -36);
    School all{};
    for (unsigned k = 0; k != 4; ++k)
        assert(all.next(0x59404200 | k << 16,dup).large);
    assert(draws == 14);
    for (unsigned family = 0; family < 3; ++family)
        for (unsigned variant = 0; variant != 4; ++variant)
            for (unsigned child = 0; child != 4; ++child) {
                auto p = offset(family,variant,child);
                assert(p.x >= 4 && p.x <= 92 && p.y <= -3 && p.y >= -92);
            }
    // First leftward stroke of the urchin over the last inlet.
    unsigned left = 1;
    float x = 4472.f;
    for (unsigned n = 0; n < 52; ++n)
        x = advance(x,4440.f,4504.f,left);
    assert(x == 4446.f && left == 1);
    x = advance(x,4440.f,4504.f,left);
    assert(x == 4445.5f);
    x = advance(x,4440.f,4504.f,left);
    assert(x == 4445.03125f);
    unsigned frames = 0;
    while (left) {
        x = advance(x,4440.f,4504.f,left);
        assert(++frames < 100 && x >= 4440.f);
    }
    assert(x == 4440.f);
    assert(advance(x,4440.f,4504.f,left) == 4440.125f);
    // A thaw far outside the authored stroke must not drive farther away.
    assert(advance(4700.f,4440.f,4504.f,left) == 4504.f && left == 1);
    assert(advance(4200.f,4440.f,4504.f,left) == 4440.f && left == 0);
}
