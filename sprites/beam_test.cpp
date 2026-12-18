#include "WiiBeam.hpp"
#include "WiiBeamData.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace wii_beam;

static void linkage() {
    Controller b{};
    const unsigned frame[]={3,8,13,18};
    unsigned clicks=0;
    for(unsigned i=1;i<=80;++i) {
        auto cues=b.tick(1,true,false,{});
        assert(bool(cues&boarded)==(i==1));
        if(cues&clicked) {
            assert(clicks<4 && i==frame[clicks]);
            ++clicks;
        }
        assert(b.motor.roll<=0 && b.motor.roll>=-4*step);
    }
    assert(clicks==4 && b.motor.roll==-6144);
    for(int i=0;i<50;++i)b.tick(1,false,true,{});
    assert(b.motor.roll==6144);
    assert(b.tick(0,false,true,{})&released);
    for(int i=0;i<50;++i)b.tick(0,false,true,{});
    assert(!b.motor.roll && !b.color && !b.palette && b.frame==0);
}

static void controls() {
    Controller b{};
    for(int i=0;i<10000;++i) {
        b.tick(2,false,false,{80+i%11,25,-505});
        assert(b.motor.roll==0);
    }
    // A single shake cannot trigger a notch.
    b.tick(2,false,false,{260,125,660});
    assert(b.motor.roll==0);
    for(int i=0;i<44;++i)b.tick(2,false,false,{255,22,-444});
    assert(b.motor.roll==step);
    for(int i=0;i<44;++i)b.tick(2,false,false,{385,13,-338});
    assert(b.motor.roll==4*step);
    for(int i=0;i<60;++i)b.tick(2,true,false,{385,13,-338});
    assert(b.motor.roll==-4*step);
    for(int i=0;i<50;++i)b.tick(2,false,false,{});
    assert(b.motor.roll==0);
    // Dismount, board at a different angle, and remain there.
    for(int i=0;i<30;++i)b.tick(0,false,false,{});
    for(int i=0;i<30;++i)b.tick(1,false,false,{-270,30,-435});
    assert(!b.motor.roll);
    for(int i=0;i<60;++i)b.tick(1,false,false,{-390,28,-332});
    assert(b.motor.roll==-step);
}

static void bones() {
    for(int i=-6144;i<=6144;++i) {
        float rad=-i*(3.14159265358979323846f/32768);
        float deg=int(i*90/16384)*(3.14159265358979323846f/180);
        for(unsigned bone=0;bone<3;++bone) {
            auto a=Rotation::joint(i,bone);
            float exact=bone==1?rad+deg:bone==2?rad-5*deg:rad;
            assert(std::fabs(a.c-std::cos(exact))<1e-5f);
            assert(std::fabs(a.s-std::sin(exact))<1e-5f);
        }
    }
    assert(sizeof(sites)/sizeof(*sites)==5);
    assert(sizeof(vertex)/sizeof(*vertex)==pointCount);
    assert(ends[0]==335 && ends[1]==464 && ends[2]==636);
    assert(std::fabs(badge[0].scale-.6f)<.001f && std::fabs(badge[10].scale-1.f)<.001f);
    assert(std::fabs(badge[10].gear-12.f)<.001f);
}

int main() {
    linkage();
    controls();
    bones();
    std::puts("t51 motion, digital overrides, placement and joints OK");
}
