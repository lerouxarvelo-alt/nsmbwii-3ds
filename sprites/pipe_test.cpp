#include "WiiPipe.hpp"
#include <cassert>
#include <cstdio>

using namespace wii_pipe;

int main() {
    constexpr Definition rising{0x0704,1312,528,64,128,1,1,0,0};
    constexpr Definition lower{0x0904,1632,784,176,112,2,3,0,0};
    constexpr Definition upper{0x0904,1632,480,48,112,2,3,0,1};
    constexpr Definition fast{0x0426,3744,736,80,32,3,2,0,0};
    Motion a{},b{};
    a.start(rising);
    for(int i=0;i<128;++i)a.advance(rising);
    assert(a.height==128 && rising.top(a.height)==-400);
    a.advance(rising);
    assert(a.height==127.5f);
    a.start(lower);
    b.start(upper);
    for(int i=0;i<128;++i) {
        a.advance(lower);
        b.advance(upper);
        assert(upper.lip(b.height)-lower.lip(a.height)==80);
        assert(upper.lip(b.height)==upper.top(b.height)-112);
    }
    assert(a.height==176 && b.height==48);
    a.start(fast);
    for(int i=0;i<32;++i)a.advance(fast);
    assert(a.height==32);
    std::puts("Wii moving pipe speeds, reversal and ceiling clearance passed");
}
