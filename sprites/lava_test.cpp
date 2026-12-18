#include "WiiLavaJet.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>

using namespace wii_lava;

static void verify(unsigned value) {
    const Jet jet{0x807, 0, 0, 488, 664, static_cast<unsigned short>(value)};
    assert(relevant(jet.key) && jet.matches(0x807,0,0));
    assert(!jet.matches(0x807,1,0) && !jet.matches(0x807,0,1));
    Motion state{};
    assert(!state.contact(0,0,108));
    state.advance(jet);
    assert(state.phase==((value&1) ? Phase::Rise : Phase::Idle));
    int time[7]{};
    int bursts=0,cycles=0;
    for(unsigned frame=0;frame<4800 && cycles<2;frame++) {
        const auto old=state.phase;
        time[unsigned(old)]++;
        state.advance(jet);
        assert(state.scale>=0 && state.scale<1.6f);
        if(old==state.phase) continue;
        if(old==Phase::Idle)assert(time[1]==(cycles?150:60));
        if(old==Phase::Wake)assert(time[2]>=24 && time[2]<=25);
        if(old==Phase::Warn)assert(time[3]>80);
        if(state.phase==Phase::Peak) {
            bursts++;
            assert(state.scale==jet.peak());
            assert(state.contact(19.20f,5,108));
            assert(!state.contact(-19.23f,5,108));
            assert(!state.contact(0,jet.peak()*108,108));
            assert(!state.contact(0,-1,108));
        }
        if(old==Phase::Fall) {
            assert(state.scale==0 && state.phase==Phase::Idle);
            assert(time[5]>20 && time[6]>10);
            cycles++;
            for(auto& v:time)v=0;
        }
    }
    assert(cycles==2 && bursts==2);
}

int main() {
    assert(!relevant(0) && !relevant(0x806));
    assert(relevant(0x801) && relevant(0x805) && relevant(0x906));
    for(unsigned value:{0u,1u,32u,33u,288u,289u,8193u,12289u,16385u,20481u})verify(value);
    std::puts("Lava jets: verified all used settings over two complete cycles.");
}
