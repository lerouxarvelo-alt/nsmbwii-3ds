#include "WiiReefStar.hpp"
#include <cassert>
#include <cmath>

using wii_reef_star::align;

static bool iceTouch(float feet, float actor, float local) {
    // Ice Mario's swimming sensor is 15 px above his feet, half-height 9.
    return std::fabs(feet + 15.f - actor - local) < 9.f + 15.f;
}

int main() {
    constexpr unsigned key = 0x104;
    const float x[] = {2992,4016,4336}, y[] = {244,260,432};
    for (unsigned id = 0; id < 3; ++id) {
        const unsigned d = id << 12;
        const float cx = x[id]+16, cy = -y[id]-16;
        float py = cy, offset = 0;
        assert(!align(0,1,0,d,cx,py,offset));
        assert(!align(0x101,1,0,d,cx,py,offset));
        assert(!align(key,0,0,d,cx,py,offset));
        assert(!align(key,1,1,d,cx,py,offset));
        assert(!align(key,1,0,d^0x1000,cx,py,offset));
        assert(!align(key,1,0,d|0x100,cx,py,offset));
        assert(!align(key,1,0,d,cx+1,py,offset));
        assert(py == cy && offset == 0);
        py -= 1;
        assert(!align(key,1,0,d,cx,py,offset));
        py += 1;
        assert(align(key,1,0,d,cx,py,offset));
        assert(py == -y[id]-19 && offset == -3);
        assert(!align(key,1,0,d,cx,py,offset));
        assert(py + offset == -y[id]-22);
        assert(!iceTouch(-y[id]-61,py,offset));
        assert(iceTouch(-y[id]-60,py,offset));
        assert(!iceTouch(-y[id]-60,cy,0));
    }
    // A stalled swimmer at the next jet band still has to move up.
    assert(!iceTouch(-352.03433f,-279,-3));
    assert(!iceTouch(-385.64197f,-279,-3));
    assert( iceTouch(-320,-279,-3));
    assert(!iceTouch(-320,-276,0));
}
