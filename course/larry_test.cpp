// Run as c++ -std=c++14 -O2 larry_test.cpp -o larry_test && ./larry_test
#define HOST_LARRY_SHOTS
#include "WiiLarryShots.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

int main() {
    using namespace larry_shots;
    assert(arena(0x116,1));
    assert(!arena(0,1) && !arena(0x116,0));
    assert(!arena(0x118,1) && !arena(0x716,1));

    for(unsigned hp=18;hp;--hp) {
        bool final=lastPhase(hp,6);
        assert(final==(hp<=6));
        const unsigned shots=final?2:1;
        assert(duration(1.f,final,shots)==60);
        assert(duration(1.2f,final,shots)==49);
        assert(duration(1.f,final,1)==(final ? 30:60));
        if(final)assert(duration(1.2f,final,1)==30);
    }
    assert(!lastPhase(0,6));
    assert(duration(0.f,false,1)==60);
    assert(fireFrame==10 && normalSpeed>1.33332f && normalSpeed<1.33334f);

    // Validate the full wrapped angle domain, including the antipode.
    for(unsigned raw=0;raw<65536;++raw) {
        unsigned right=aim(raw,false),left=aim(raw,true);
        assert(right<=0x3000 || right>=0xd000);
        assert(left>=0x5000 && left<=0xb000);
        assert(aim(right,false)==right);
        assert(aim(left,true)==left);
        assert(right==(raw<=0x8000? (raw>0x3000 ? 0x3000:raw)
                                  : (raw<0xd000 ? 0xd000:raw)));
        assert(left==(raw<0x5000 ? 0x5000 : raw>0xb000 ? 0xb000:raw));
    }
    assert(aim(0x8000,false)==0x3000 && aim(0x8001,false)==0xd000);

    // Typical first arena positions, signed Y increasing upwards.
    auto shot=[](float x,float y,bool left) {
        const float rad=6.28318530718f/65536.f;
        return aim(unsigned(std::lround(std::atan2(y,x)/rad)),left);
    };
    assert(shot(-145.f,-6.f,true)>0x8000);
    assert(shot(-145.f,43.f,true)<0x8000);
    assert(shot(0.f,48.f,true)==0x5000);
    assert(shot(0.f,-48.f,false)==0xd000);
    assert(shot(45.f,3.f,true)==0x5000);
    assert(shot(-45.f,-3.f,false)==0xd000);
    assert(shot(-145.f,0.f,true)==0x8000);
    assert(shot(145.f,0.f,false)==0);

    // First wall / floor or ceiling reversal ends the orb. Detachment,
    // movement while winding up and natural deletion are not rebounds.
    assert(reflected(1,1,-1,1));
    assert(reflected(1,-1,1,1));
    assert(reflected(-1,1,-1,-1));
    assert(reflected(0,1,0,-1));
    assert(!reflected(0,0,-1,-1));
    assert(!reflected(-1,-1,0,0));
    assert(!reflected(-1,-1,-1,-1));
    std::puts("Larry attack checks passed");
}
