// Pure host tests. No game data required.
#include "../sprites/PatrolGoomba.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

using namespace patrol_goomba;
static bool near(float a, float b) { return std::abs(a-b)<.0001f; }

static unsigned population(unsigned size, bool pound) {
    unsigned n=1;
    for (unsigned i=0; i<children(size,pound); ++i) {
        const auto b=child(size,pound,i);
        assert(b.size<size && b.size>=1);
        n+=population(b.size,pound);
    }
    return n;
}

int main() {
    unsigned active=0;
    for(unsigned key=0; key<=65535; ++key){
        assert(tier(key,1)==0);
        if(tier(key,0)) ++active;
    }
    assert(active==2 && tier(0x122,0)==2 && tier(0x123,0)==3);
    assert(tier(0x121,0)==0 && tier(0,0)==0);
    assert(body(2).halfHeight==12 && body(2).radius==14 && body(2).speed==.25f);
    assert(body(3).halfHeight==20 && body(3).radius==18 && body(3).speed==.125f);
    assert(body(2).foot==12 && body(2).side==16);
    assert(body(3).foot==16 && body(3).side==20);
    assert(bounce(1)==.75f && bounce(2)==.5f && brakeFrames==10);
    for (unsigned size : {2u,3u}) {
        auto left=iceBox(size,true), right=iceBox(size,false);
        assert(left.x==2 && right.x==-2 && left.y==-2 && right.y==-2);
        assert(near(left.radius,size==3?27.2f:20.8f));
        assert(near(left.height,size==3?55.68f:42.88f));
        assert(left.radius==right.radius && left.height==right.height);
        for (bool pound : {false,true}) {
            Unit u{};
            u.start(12,size);
            assert(!u.release() && u.phase==Walk);
            u.press(pound);
            for(int i=0; i<7; ++i){
                assert(!u.release());
                u.press(!pound);
            }
            assert(u.pound==pound && u.release() && u.phase==Finished);
            u.press(pound);
            assert(!u.release() && u.phase==Finished);
            const auto n=children(size,pound);
            assert(n==(size==3 && pound?4:2));
            for(unsigned i=0; i<n; i+=2) {
                const auto a=child(size,pound,i), b=child(size,pound,i+1);
                assert(a.size==b.size && a.size==(size==3 && !pound ? 2u:1u));
                assert(a.x==-b.x && a.x>0 && a.vx==-b.vx && a.vx>0);
                assert(a.vy==b.vy && a.y==b.y);
                if(size==3 && pound) {
                    assert(a.x==8 && a.y==(i?0:16) && a.vx==(i?1.f:.5f) && a.vy==(i?4:5));
                } else if(size==3) {
                    assert(a.x==9 && a.y==0 && a.vx==.75f && a.vy==3.5f);
                } else {
                    assert(a.x==(pound?9:4) && a.y==0 && a.vx==.5f && a.vy==(pound?5:3));
                }
                u.start(24,3);
                u.born(a);
                assert(u.id==24 && u.age==0 && u.size==a.size && u.phase==Rise && u.vx==a.vx);
            }
        }
    }
    assert(children(1,false)==0 && children(1,true)==0);
    assert(4*population(2,false)==12 && 2*population(3,false)==14);
    assert(4*population(2,true)==12 && 2*population(3,true)==10);
    std::puts("Patrol tests passed. Two rooms, both shell sizes, four split patterns, bounded births.");
}
