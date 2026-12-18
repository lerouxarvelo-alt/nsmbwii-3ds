// Compile this twice with -DTWIN_LARRY_BLOCKS=1 and 0.
#define HOST_LARRY_SHOTS
#include "WiiLarryShots.hpp"
#include <cassert>

int main() {
    using namespace larry_shots;
    for(unsigned key=0;key<=0x92f;++key)for(unsigned area=0;area<4;++area) {
        bool wanted=area==1 && (key==0x116 || (TWIN_LARRY_BLOCKS && key==0x118));
        assert(arena(key,area)==wanted);
    }
    assert(lastPhase(6,6) && !lastPhase(7,6));
    assert(duration(1.f,false,1)==60);
    assert(duration(1.2f,true,2)==49);
    assert(duration(1.2f,true,1)==30);
    assert(aim(0x8000,true)==0x8000);
    assert(aim(0,true)==0x5000);
    assert(reflected(-1.f,.1f,1.f,.1f));
    assert(!reflected(-1.f,.1f,-1.f,.1f));
}
