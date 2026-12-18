#define HOST_LARRY_CLIPS
#include "WiiLarryClips.hpp"
#include <cstdio>
#include <cassert>
#include <cmath>
using namespace larry_clips;
struct Mat { float rows[3][4]; };

int main() {
    Intro seen={};
    for(int i=0;i<42;++i) {
        assert(seen.advance(71,Wait)==(i==0));
        assert(seen.clip==Idle && seen.frame==0);
    }
    for(int i=0;i<=63;++i) {
        assert(seen.advance(71,Watch)==(i==0));
        assert(seen.clip==(i<63?StartTaunt:HoldTaunt));
        assert(seen.frame==(i<63?i:0));
    }
    for(int i=0;i<107;++i) {
        seen.advance(71,Roar);
        assert(seen.clip==Taunt && seen.frame==i);
    }
    for(int i=0;i<33;++i) {
        seen.advance(71,Ready);
        assert(seen.clip==EndTaunt && seen.frame==i);
    }
    seen.advance(71,0x605868);
    assert(seen.clip==Off);
    assert(seen.advance(80,Wait));
    assert(seen.tick==0);
    int n=0;
    for(auto& t:tracks) {
        n+=t.last+1;
        for(int tick=-2;tick<=2*t.last+2;++tick) {
            poses::JointFrame f(t,tick/2.f);
            for(unsigned j=0;j<21;++j) {
                Mat m;
                joint(f,j,m);
                for(auto& r:m.rows) {
                    float len=r[0]*r[0]+r[1]*r[1]+r[2]*r[2];
                    assert(std::abs(len-1.f)<.00001f);
                    assert(std::abs(r[3])<32.f);
                }
                auto& a=m.rows[0];auto& b=m.rows[1];auto& c=m.rows[2];
                float det=a[0]*(b[1]*c[2]-b[2]*c[1])+a[1]*(b[2]*c[0]-b[0]*c[2])
                        +a[2]*(b[0]*c[1]-b[1]*c[0]);
                assert(std::abs(det-1.f)<.00001f);
            }
        }
    }
    assert(n==634);
    std::puts("Larry greeting, 634 authored poses and subframes OK");
}
