#include "WiiSeaFoam.hpp"

#include <cassert>
#include <cmath>

using namespace wii_sea_fx;

static bool near(float a, float b) { return std::fabs(a-b) < .0001f; }
static float sine(unsigned phase) { return std::sin(phase*6.28318530718f/65536); }
static unsigned count(const Field& f) {
    unsigned n=0;
    for (const auto& p:f.drops) if (p.type) ++n;
    return n;
}

static void player() {
    Breath b{};
    assert(!b.ready(0,0,true,0,0,0));
    assert(!b.ready(0,1,true,0,0,0));
    assert(b.ready(0,90,true,0,0,0));
    assert(!b.ready(0,91,false,10,0,0));
    assert(!b.ready(0,92,true,10,0,0));
    assert(!b.ready(0,96,true,13,0,0));
    assert(b.ready(0,136,true,18,0,0));
    assert(!b.ready(1,157,true,21,0,0));

    Random r{};
    assert(r.next()==1013904223u);
    Field field{};
    field.reset();
    field.emit(1,25,20,30,0);
    field.emit(2,22,20,30,1);
    assert(count(field)==40);
    assert(field.drops[0].radius==2.f && field.drops[20].radius==2.8f);
    field.emit(3,1,20,30);
    auto& d=field.drops[40];
    assert(d.radius==4.f && d.power>=.2f && d.power<1.f && d.alpha==255);
    d.phase=16384;
    d.power=.5f;
    d.step(1,1000);
    assert(d.phase==16784 && near(d.x,20.3f) && near(d.y,31.05f));
    Point corners=d.size(1,-1);
    assert(near(corners.x,4.5f) && near(corners.y,3.5f));
    field.update(1000,34,sine);
    assert(!count(field));
}

static void pipe() {
    Field f{};
    for (unsigned dir=0; dir<4; ++dir) {
        f.reset();
        f.vent(1,dir,false,0,0);
        f.vent(2,dir,true,0,0);
        assert(!count(f));
        f.vent(2,dir,false,0,0);
        assert(count(f)==2);
        Drop& d=f.drops[0];
        assert(d.type==10+dir && d.radius==4.8f && d.life==28);
        assert(d.power>=.7f && d.power<1.f);
        if (dir<2) assert(std::fabs(d.x)<=12 && d.y==(dir==0 ? 1 : -1));
        else assert(std::fabs(d.y)<=12 && d.x==(dir==2 ? 1 : -1));
        d.phase=0;
        d.power=1;
        float x=d.x,y=d.y;
        d.step(0,1000);
        assert(d.phase==2200 && d.life==27 && d.alpha==255);
        assert(near(d.x-x,dir==2 ? 3.24f : dir==3 ? -3.24f : 0.f));
        assert(near(d.y-y,dir==0 ? 3.24f : dir==1 ? -3.24f : 0.f));
        for (int i=1; i<28; ++i) d.step(0,1000);
        assert(d.alpha==255 && !d.life && d.power==1.f);
        d.step(0,1000);
        assert(d.alpha==230 && near(d.power,.95f));
        for (int i=0;i<9;++i) d.step(0,1000);
        assert(d.alpha==5 && d.type);
        d.step(0,1000);
        assert(!d.alpha && !d.type);
    }
    f.reset();
    for (int t=0;t<180;++t) {
        for (unsigned dir=0;dir<4;++dir) f.vent(t,dir,false,0,0);
        f.update(200,999,sine);
        assert(count(f)<=152);
    }
    assert(count(f)==152);
    for (int t=0;t<39;++t) f.update(200,999,sine);
    assert(!count(f));
    f.emit(1,800,0,0);
    assert(count(f)==poolSize);
    f.update(-1,999,sine);
    assert(!count(f));
}

static void enemies() {
    SchoolAir school{};
    school.reset();
    for (unsigned i=0; i<193; ++i) {
        // One ordinary bubble at 0,64,128,192, plus a cue at 64.
        assert(school.pulse(150,i>=64 && i<67) == unsigned(!(i%64)) + (i==64 ? 10 : 0));
        if (i<50 || i>=100) {
            // A second fish freezes for 50 frames before resuming.
            unsigned alive = i<50 ? i : i-50;
            assert(school.pulse(151,false) == unsigned(!(alive%64)));
        }
    }
    for (unsigned i=0; i<125; ++i) assert(school.pulse(i,false)==1);
    assert(!school.pulse(124,false));
    school.reset();
    assert(school.pulse(124,false)==1);
}

int main() {
    enemies();
    player();
    pipe();
}
