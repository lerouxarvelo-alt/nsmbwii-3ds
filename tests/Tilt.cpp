#include "../sprites/WiiTilt.hpp"
#include <cassert>
#include <cmath>
using namespace wii_tilt;
struct Point {short x,y;};

int main(){
    constexpr Point p[]={{368,440},{312,440},{368,440},{384,440},{496,328},{568,328}};
    Travel t{};
    assert(!t.tick(p,0,1) && !t.tick(p,2,1) && !t.tick(p,33,1));
    assert(t.tick(p,6,0) && t.x==368 && t.y==440);
    auto trip=[&](int dir){
        assert(t.tick(p,6,dir) && t.started);
        int elapsed=0;
        while(!t.stopped && elapsed<150){
            float x=t.x,y=t.y;
            ++elapsed;
            // Releasing and then pressing the opposite direction in flight
            // must not slow or reverse a latched platform.
            assert(t.tick(p,6,elapsed>12?-dir:0) && !t.started);
            assert(std::isfinite(t.x)&&std::isfinite(t.y));
            assert(std::hypot(t.x-x,t.y-y)<6.001f);
            assert(t.x>=344 && t.x<=536 && t.y>=328 && t.y<=440);
            if(t.x>384 && t.x<496)assert(std::abs(t.y+t.x-824)<.012f);
            if(elapsed==1)assert(std::abs(t.velocity-.01f)<.00001f);
            if(elapsed==10)assert(std::abs(t.velocity-.55f)<.0001f);
        }
        assert(t.stopped && !t.heading && !t.velocity && !t.acceleration);
        assert(dir>0 ? t.x>529 && t.x<536 : t.x>344 && t.x<351);
        float x=t.x,y=t.y;
        for(int i=0;i<18;++i)assert(t.tick(p,6,dir)&&!t.started&&!t.stopped&&t.x==x&&t.y==y);
        return elapsed;
    };
    assert(trip(1)==58);
    assert(trip(-1)==61);
    int third=trip(1);
    assert(third==61 || third==62);
    for(int k=0;k<100;++k){
        int n=trip(k&1?1:-1);
        assert(n>=60 && n<=62);
    }
    const Point absent[]={{20,40},{16,0},{32,40}};
    Travel bad{};
    assert(!bad.tick(absent,3,1));
    const Point vertical[]={{48,40},{48,10},{48,40},{48,150}};
    Travel up{};
    for(int k=0;k<120;k++)assert(up.tick(vertical,4,-1));
    assert(up.lastStop==-1 && up.y>=18 && up.y<24.2f);
    for(int k=0;k<120;k++)assert(up.tick(vertical,4,1));
    assert(up.lastStop==1 && up.y<142 && up.y>135.8f);
    Switch sw{544,416};
    assert(!sw.touched(552,416,false,false));
    assert(sw.touched(552,416,false,true));
    assert(sw.touched(552,448,true,false));
    assert(!sw.touched(528,448,true,false));
    assert(!sw.touched(552,445,false,false));
    assert(!sw.touched(552,480,true,false));
}
