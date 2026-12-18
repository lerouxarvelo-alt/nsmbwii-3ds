#include <cassert>
#include <cmath>
#include "Arrival.hpp"

struct TestFile { unsigned active, flags[9][48]; };
using arrival::Sequence;
#if TWIN_GRASSLAND
static constexpr float leftEdge=251.f, lowEdge=52.f, homeX=284.f, homeY=52.f;
static constexpr float towerTop=40.f;
static constexpr int spawnX=141;
#else
static constexpr float leftEdge=233.f, lowEdge=49.f, homeX=242.f, homeY=48.35f;
static constexpr float towerTop=38.f;
static constexpr int spawnX=134;
#endif
static void verify(const Sequence& s) {
    const auto cam=s.camera();
    assert(cam.center>=leftEdge && cam.center<=477.f && cam.top>=25.f && cam.top<=lowEdge);
    const auto ship=s.ship(),boss=s.larry(false,s.age+65);
    if(ship.visible)assert(ship.index>=0&&ship.index<3);
    if(boss.visible)assert(boss.index>=0&&boss.index<8);
    assert(!s.larry(true,s.age+65).visible);
    const auto h=s.player();
    assert(h.x>=spawnX&&h.x<=242&&h.y>=141&&h.y<=169);
    assert(h.scale>=0.f&&h.scale<=1.f);
}
static void towerReturn(){
    using Chase=arrival::TowerChase;
    Chase c{};
    // Replayed exits, alternate-only exits, open castles and other
    // courses never start the tower event. Coin bits do not gate it.
    for(unsigned prev=0;prev<32;prev++)for(unsigned now=0;now<32;now++){
        c.begin(1,true,prev,now,false);
        assert(c.live==(!(prev&3u)&&bool(now&1u)));
        c.begin(1,false,prev,now,false);assert(!c.live);
        c.begin(1,true,prev,now,true);assert(!c.live);
        c.begin(0,true,prev,now,false);assert(!c.live);
    }
    c.begin(1,true,0,1,false);
    for(int i=0;i<98;++i)c.advance(i==0,true);
    assert(!c.cut&&!c.ready&&c.age==98);
    c.advance(false,false);c.advance(true,true);assert(c.cut==1);
    c.begin(1,true,1,1,false);assert(!c.live&&!c.age&&!c.cut);
    for(unsigned i=0;i<18;++i){
        auto f=Chase::entry(i);
        assert(f.actor.visible==(i<Chase::emerge));
        if(f.actor.visible)assert(f.actor.x==476&&f.size>=0.f&&f.size<=1.f);
    }
    // Exercise the natural path and a skip on each eligible frame.
    for(unsigned press=1;press<=Chase::end+1;++press){
        c.begin(1,true,0,1,false);
        auto prev=c.camera();
        unsigned ticks=0;
        while(c.live){
            assert(++ticks<=Chase::end);
            assert(c.advance(ticks==press,ticks==press));
            const auto view=c.camera();
            assert(std::fabs(view.center-prev.center)<15.1f);
            assert(view.center<863.f&&view.center>=475.f&&view.top>9.f&&view.top<=towerTop);
            prev=view;
            auto f=c.pose();
            auto p=f.actor;
            if(!c.cut&&c.age==Chase::first)assert(p.visible&&p.x==476&&p.y==88);
            if(!c.cut&&c.age==Chase::first+Chase::flight)assert(p.visible&&p.x==602&&p.y==169);
            if(!c.cut&&c.age==Chase::second+Chase::flight)assert(p.visible&&p.x==818&&p.y==169);
            if(!c.cut&&c.age>=Chase::inside)assert(!p.visible);
            if(!p.visible)continue;
            assert(p.index>=0&&p.index<8&&f.size>=0.f&&f.size<=1.f);
            assert(std::fabs(float(p.x)-view.center)<140.f);
            assert(float(p.y)-view.top>=26.f*f.size);
            assert(float(p.y)-view.top<190.f);
        }
        assert(!c.advance(true,true));
        assert(std::fabs(c.camera().center-476.f)<.1f);
        if(press>1&&press<=Chase::end-Chase::cutLength)
            assert(ticks==press-1+Chase::cutLength);
        else assert(ticks==Chase::end);
    }
}

int main() {
    towerReturn();
    TestFile r{};
    auto& s=arrival::state;
    for(int i=0;i<3;++i){
        s.select(r,i);
        s.begin(1,1,true);
        assert(s.pending && !s.live);
        s.begin(1,1,false);
        assert(!s.pending && s.live);
        s.begin(1,1,false);
        assert(!s.live);
    }
    s.select(r,3);s.begin(1,1,false);assert(!s.live);
    s.select(r,1);s.begin(2,1,false);assert(!s.live);
    s.select(r,1);s.begin(1,2,false);assert(!s.live);
    r.active=1;s.select(r,0);s.begin(1,1,false);assert(!s.live);
    r.active=0;r.flags[8][47]=2;s.select(r,0);s.begin(1,1,false);assert(!s.live);
    r={};
    // Skip is available only after a neutral tick. Sweep every possible
    // skip point, including the first and last ticks of the return walk.
    for(unsigned press=1;press<=766;++press){
        s.select(r,0);s.begin(1,1,false);
        assert(!s.larry(false,0).visible);
        unsigned ticks=0;
        auto cam=s.camera();
        while(s.live){
            verify(s);
            assert(ticks<770);
            if(!s.skip){
                if(s.age==150)assert(cam.center==476.f);
                if(s.age==271)assert(s.larry(false,0).y==88);
                if(s.age==710)assert(s.player().x==188&&!s.player().walk);
                if(s.age==760)assert(s.player().x==242&&!s.player().walk);
            }
            bool hit=ticks==press;
            assert(s.advance(65+ticks,hit,hit));
            ++ticks;
            const auto next=s.camera();
            assert(std::fabs(next.center-cam.center)<10.f);
            cam=next;
        }
        assert(s.prompt==64+ticks && s.player().x==242);
        assert(std::fabs(cam.center-homeX)<.1f && std::fabs(cam.top-homeY)<.1f);
        assert(!s.advance(66+ticks,true,true));
        assert(s.larry(false,0).visible&&!s.ship().visible);
    }
    s.select(r,0);s.begin(1,1,false);
    for(int i=0;i<222;++i)assert(s.advance(i+65,i==0,true));
    assert(!s.skip && !s.ready && s.age==222);
    s.advance(287,false,false);assert(s.ready);
    s.advance(288,true,true);assert(s.skip==1);
    s.select(r,0);s.begin(1,1,false);
    for(unsigned i=0;i<765;++i)assert(s.advance(i+65,false,false));
    assert(!s.skip&&!s.live&&s.prompt==829);
}
