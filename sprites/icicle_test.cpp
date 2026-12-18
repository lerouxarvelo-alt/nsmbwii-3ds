#include <cassert>
#if __has_include("WiiIcicleData.hpp")
#include "WiiIcicleData.hpp"
#else
#include "WiiIcicle.hpp"
#endif

using namespace wii_icicle;

int main() {
#if __has_include("WiiIcicleData.hpp")
    unsigned n[6]={};
    static_assert(sizeof(poses)/sizeof(*poses)==189);
    static_assert(sizeof(points)/sizeof(*points)==211);
    static_assert(sizeof(frames)==16384);
    static_assert(sizeof(meshes)/sizeof(*meshes)==6);
    unsigned particles[32]={};
    for(unsigned i=0;i<sizeof(frames);i+=2) {
        unsigned block=i/128;
        unsigned cell=block/32*8+block%16/2;
        if(frames[i]&15)++particles[cell];
    }
    for(unsigned covered:particles)assert(covered>0);
    for(auto& p:points) {
        assert(p.mesh<5 && p.x>0 && p.y>0);
        ++n[p.mesh];
        Motion q{};
        if(p.fixed())continue;
        for(int tick=0;tick<170;++tick) {
            q.advance(p,0);
            assert(q.pose(p)<189);
            if(tick==90)q.impact(p);
        }
        if(p.giant())assert(q.phase==Phase::Landed);
    }
    assert(n[0]+n[1]==91 && n[2]+n[3]==107 && n[4]==13);
#endif
    constexpr Point fixed{536,336,0x303,1,0,1,1};
    constexpr Point small{616,336,0x303,1,0,2,0};
    constexpr Point longOne{712,336,0x303,1,0,3,1};
    constexpr Point giant{640,336,0x303,2,0,4,0};
    constexpr Point tilt{3256+8,272,0x318,0,1,4,0xd11};
    Motion state{};
    assert(fixed.matches(0x303,1,0) && !fixed.matches(0x303,2,0));
    assert(!fixed.matches(0x318,1,0) && !fixed.matches(0x303,1,1));
    for(int i=0;i<100;++i)state.advance(fixed,0);
    assert(state.phase==Phase::Idle && state.contact(fixed,0,41,6,12));
    assert(!state.contact(fixed,0,44,6,12) && !state.contact(fixed,12,41,6,12));
    state.advance(small,-65);
    assert(state.phase==Phase::Idle);
    state.advance(small,-64);
    for(int i=0;i<32;++i) {
        assert(state.phase==Phase::Tremor && state.pose(small)==unsigned(i));
        state.advance(small,-100);
    }
    assert(state.phase==Phase::Falling && state.pose(small)==32);
    state.advance(small,0);
    assert(state.offset==.15625f);
    for(int i=0;i<48;++i)state.advance(small,0);
    assert(state.velocity==4 && state.offset>140 && state.offset<149);
    state.impact(small);
    for(int i=0;i<30;++i) {
        assert(state.phase==Phase::Gone && !state.contact(small,0,1,6,16));
        state.advance(small,0);
    }
    for(int i=0;i<240;++i) {
        assert(state.phase==Phase::Growing);
        if(i==120)assert(state.scale()==.5f);
        state.advance(small,0);
    }
    assert(state.phase==Phase::Idle && state.scale()==1);
    assert(!state.contact(small,0,41,6,12) && state.contact(longOne,0,41,6,12));
    assert(state.pose(longOne)==55 && state.pose(giant)==110);
    state.advance(giant,-129);
    assert(state.phase==Phase::Idle);
    state.advance(giant,-128);
    for(int i=0;i<32;++i)state.advance(giant,0);
    assert(state.contact(giant,0,76,6,12) && !state.contact(giant,0,64,6,12));
    state.impact(giant);
    for(int i=0;i<500;++i)state.advance(giant,0);
    assert(state.phase==Phase::Landed && state.turn==0);
    assert(tilt.rail() && tilt.trigger()==336 && tilt.tilts());
    state.impact(tilt);
    for(int i=0;i<500;++i)state.advance(tilt,0);
    assert(state.phase==Phase::Landed && state.turn==-5461);
}
