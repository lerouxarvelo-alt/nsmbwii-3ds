// Host regression. Supply a generated WiiCoinData.hpp via -I.
#include <cassert>
#include <cmath>
#include <cstdio>
#include "WiiBolt.hpp"
#include "WiiCoinData.hpp"

using namespace wii_bolts;
using wii_coins::bolts;

static void controller() {
    Spin s{};
    assert(s.start(true));
    assert(!s.start(true));
    unsigned volleys=0;
    for(unsigned i=0;i<20;++i) {
        s.tick();
        if(s.volley())++volleys;
    }
    assert(volleys==2 && s.left==10 && !s.start(true));
    s.tick();
    const auto last=s.turn;
    assert(s.start(true) && s.left==30 && s.turn==last);
    for(unsigned i=0;i<30;++i)s.tick();
    assert(!s.left && s.age==51 && s.turn==(51*8192u&65535u));
    s.cancel();
    assert(!s.age && !s.turn && !s.left);
    assert(Spin::centerStep(17.f,10.f)==16.f);
    assert(Spin::centerStep(8.f,10.f)==9.f);
    assert(Spin::centerStep(9.5f,10.f)==10.f);
}

static void pairs() {
    unsigned linked=0;
    for(const auto& a:bolts)if(a.driver) {
        unsigned followers=0;
        for(const auto& b:bolts)if(!b.driver && group(b)==group(a)) {
            ++followers;
            assert(sign(a)==-sign(b) && span(b)==128.f && speed(a)==1.3f);
            assert(center(a)==(group(a)==1?3280:3632));
            assert(center(b)==(group(a)==1?3456:3888));
            Motion m{};
            assert(m.top(a)==-float(a.y)+8 && m.top(b)==-float(b.y)+8);
            for(unsigned q=0;q<20;++q)m.advance(a,false);
            assert(!m.distance && !m.angle);
            for(unsigned i=0;i<30;++i)m.advance(a,true);
            m.advance(a,false);
            assert(std::fabs(m.distance-39)<.001f && m.phase==Motion::Brake);
            m.advance(a,false);
            assert(m.phase==Motion::Returning);
            float before=m.distance;
            m.advance(a,false);
            assert(m.distance==before-.2f);
            for(unsigned i=0;i<110;++i) {
                m.advance(a,true);
                assert(m.delta(a)+m.delta(b)==0 && m.distance<=128);
            }
            assert(m.distance>127);
            for(unsigned i=0;i<660;++i)m.advance(a,false);
            assert(m.phase==Motion::Rest && !m.distance);
            for(auto& c:wii_coins::sites)if(c.mode==6 && c.owner==group(b))++linked;
        }
        assert(followers==1);
    }
    assert(linked==17);
}
int main(){
    controller();
    pairs();
    std::puts("Verified both screw pairs, 17 linked coins, spin renewal, and automatic return.");
}
