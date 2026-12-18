#include "WiiFlying.hpp"
#include <cassert>

int main() {
    using namespace wii_flying;
    Route first{Wing,1216,576,0x111},second{Heavy,1312,496,0x111};
    assert(first.center(600)==1074 && second.center(600)==1170);
    Route fast{Wing,10432,512,0x311};
    assert(fast.center(8000)==4440 && fast.direction()==-1);
    Ride small{},heavy{};
    for(int frame=0;frame<90;++frame) {
        small.step(false,true,false);
        heavy.step(true,true,false);
        if(!frame)assert(small.speed<0 && heavy.speed<0);
    }
    assert(small.offset>40 && small.speed==1);
    assert(heavy.offset< -44 && heavy.speed==-.5f);
    for(int frame=0;frame<280;++frame) {
        small.step(false,false,false);
        heavy.step(true,false,false);
    }
    assert(!small.offset && !heavy.offset);
    Ride overlap{};
    for(unsigned frame=0;frame<200;++frame)
        overlap.step(false,(frame&1)==0,false);
    assert(overlap.offset>50 && overlap.speed==1);
    overlap.step(false,false,false);
    assert(!overlap.occupied);
    Chain chain{};
    for(unsigned k=0;k<72;++k) {
        assert(chain.land(k));
        assert(!chain.land(k));
        assert(chain.reward()==((k+1)%8==0));
    }
    assert(!chain.land(96) && chain.count==72);
    Route ray{Ray,512,448,0x2028};
    Arc arc{};
    arc.sample(ray,31,480.f);
    assert(!arc.visible);
    arc.sample(ray,32,480.f);
    assert(arc.visible && arc.y==-544.f);
    arc.sample(ray,560,480.f);
    assert(arc.visible && arc.y> -286 && arc.y< -273);
    assert(arc.x>831 && arc.x<834);
    arc.sample(ray,1100,480.f);
    assert(!arc.visible);
    ray.flags|=0x100;
    arc.sample(ray,560,480.f);
    assert(arc.visible && arc.x<220);
}
