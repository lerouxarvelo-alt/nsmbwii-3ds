#include "../sprites/WiiBurrow.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace wii_burrow;

static void check(const Site& site) {
    std::array<Vec,Site::maxSides> rim{};
    unsigned n=site.outline([&](unsigned i,Vec p) {
        assert(i<rim.size());
        rim[i]=p;
    });
    assert(n==((site.model==1)?120:115));
    double winding=0;
    for(unsigned i=0;i<n;++i) {
        Vec a=rim[i], b=rim[(i+1)%n];
        winding+=a.x*b.y-b.x*a.y;
        assert(std::hypot(a.x-b.x,a.y-b.y)>.5f);
        assert(std::hypot(a.x,a.y)>=351.9f && std::hypot(a.x,a.y)<400.05f);
    }
    assert(winding<0);
    // Verify each mouth and the contact corners throughout an entire turn.
    // The main and inset meshes must share their collision pivot.
    unsigned tests=0;
    for(unsigned t=0;t<65536;t+=7) {
        Rotation r(t);
        for(unsigned i=0;i<site.holes();++i) {
            Vec mouth=site.mouth(t,i);
            unsigned arm=(site.holes()==8?(8-i)%8:0)*15;
            Vec left=rim[arm+2], right=rim[arm+3];
            auto v=r.forward(.5f*(left.x+right.x),.5f*(left.y+right.y));
            assert(std::fabs(mouth.x-site.x-v.x)<.002f);
            assert(std::fabs(mouth.y+site.depth-v.y)<.002f);
            auto at=Rotation(site.phase(t,i));
            if(at.c>.51f) {
                assert(site.lip(t,mouth.x,mouth.y)==int(i));
                Vec far=at.forward(15,352);
                assert(site.lip(t,far.x+site.x,far.y-site.depth)==-1);
                Vec high=at.forward(0,399);
                assert(site.lip(t,high.x+site.x,high.y-site.depth)==-1);
                ++tests;
            } else if(at.c<.49f) {
                assert(site.lip(t,mouth.x,mouth.y)==-1);
            }
        }
    }
    assert(tests>2900*site.holes());
}
int main() {
    const Site first={257,0,0,1912,944,0xe000401,1,0,0};
    const Site second={257,0,0,5640,928,0xe000501,0,0,1};
    const Site cave={0x602,3,0,6440,992,0x100711,2,0,0};
    assert(first.start()==8192 && second.start()==8192 && cave.start()==0);
    assert(first.speed()==-12 && second.speed()==-12 && cave.speed()==-25);
    assert(first.entry()==4 && second.entry()==5 && cave.entry()==7);
    assert(first.lip(first.start(),1912,-592)==7);
    assert(second.lip(second.start(),5640,-576)==-1);
    assert(second.lip(second.angle(683),5640,-576)==0);
    check(first);check(second);check(cave);
    std::puts("PASS  moving pipe angles, entrance masks and continuous lip collision");
}
