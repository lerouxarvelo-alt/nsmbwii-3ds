// Build and run this standalone with a C++17 compiler.
#define TWIN_SWITCH_BEAT_HOST 1
#include "SwitchBeat.hpp"
#include <cassert>

int main() {
    using namespace switch_beat;
    unsigned low=0, normal=0;
    for(unsigned t=540;t>0;--t) {
        unsigned left=t-1;
        unsigned old=left==0?expired:left%64?0:left<=192?warning:tick;
        unsigned got=cadence(t,left,0,old);
        if(got==warning)++low;
        if(got==tick)++normal;
        unsigned expected=left==0?expired:left%60?0:left<=180?warning:tick;
        assert(got==expected);
        for(unsigned other=0;other<8;++other) {
            unsigned all=old|other;
            unsigned result=cadence(t,left,other,all);
            assert((result&other)==other);
            if(other&expired)assert(result==all);
            assert(cadence(t,t,other,all)==all);
            assert(cadence(t,t+1,other,all)==all);
        }
    }
    assert(low==3 && normal==5);
}
