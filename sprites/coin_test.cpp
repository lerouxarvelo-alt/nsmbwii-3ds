// Host regression. Supply a generated WiiCoinData.hpp via -I.
#include <cassert>
#include <cmath>
#include <cstdio>
#include "WiiCoin.hpp"
#include "WiiCoinData.hpp"
using namespace wii_coins;

template<typename T,unsigned long N>
static constexpr unsigned count(const T (&)[N]) {return N;}

static void hillsAndRings() {
    const unsigned xs[]={1464,4184,6440,3736};
    const int speed[]={-12,12,-71,12};
    assert(rooms[0].key==0x101 && rooms[0].area==0 && rooms[0].zone==0);
    assert(rooms[0].hill==0 && rooms[0].nHills==4);
    for(unsigned i=0;i<4;++i) {
        assert(hills[i].x==xs[i] && hills[i].speed()==speed[i]);
        assert(hills[i].radius()==(i==2 ? 144 : 400));
        assert(hills[i].centerY()==-float(hills[i].y)-hills[i].radius());
    }
    for(auto& hill:hills) {
        assert(hill.radius()>0);
        assert(hill.angle(0)==hill.angle(65536));
        assert(hill.angle(65535)==(unsigned(-hill.speed())&65535));
    }
    for(const auto& ring:rings) {
        assert(ring.parent<count(hills));
        auto& hill=hills[ring.parent];
        double radius=hill.radius()+8+16*ring.distance;
        for(unsigned angle=0;angle<65536;angle+=93) {
            Point q=orbit(hill,ring,angle);
            double theta=(int(angle)-int(ring.angle<<8))*(6.283185307179586/65536);
            assert(std::abs(q.x-hill.x+radius*std::sin(theta))<0.002);
            assert(std::abs(q.y-hill.centerY()-radius*std::cos(theta))<0.002);
        }
    }
}

static void groups() {
    unsigned regular=0,switched=0;
    for(const auto& r:rooms) {
        Applause ap{};
        assert(!ap.complete(r));
        assert(r.count<=128 && r.nBlue<=128);
        for(unsigned i=0;i<r.nRings;++i) {
            auto p=rings[r.ring+i].parent;
            assert(p>=r.hill && p<r.hill+r.nHills);
        }
        auto group=sites+r.first;
        auto group2=blue+r.blue;
        for(unsigned i=0;i<r.count;++i)if(group[i].mode==8) {
            assert(ap.normal(group,r.count,group[i].x, -float(group[i].y)));
            assert(!ap.normal(group,r.count,group[i].x, -float(group[i].y)));
            assert(ap.complete(r)==(ap.normalCount==r.quota && !r.nBlue));
            ++regular;
        }
        for(unsigned i=0;i<r.nBlue;++i) {
            assert(ap.switched(group2,r.nBlue,group2[i].x,group2[i].y));
            assert(!ap.switched(group2,r.nBlue,group2[i].x,group2[i].y));
            assert(ap.complete(r)==(i+1==r.nBlue));
            ++switched;
        }
    }
    assert(regular==163 && switched==982);
}

static void beats() {
    Dance d{};
    for(unsigned i=0;i<7;++i)d.tick(113,false);
    assert(!d.started && !d.elapsed);
    d.tick(113,true);
    assert(d.started && d.beat==0 && !d.elapsed);
    assert(d.at(steps,false).x==-16 && d.at(steps,true).x==16);
    for(unsigned i=0;i<20;++i)d.tick(113,false);
    d.tick(113,true); // Too early
    assert(d.beat==0 && d.elapsed==21*113);
    for(unsigned i=22;i<32;++i)d.tick(113,false);
    d.tick(113,true);
    assert(d.beat==1 && !d.elapsed);
    assert(d.at(steps,false).x==16 && d.at(steps,true).x==-16);
    for(unsigned i=0;i<130;++i)d.tick(113,false);
    assert(d.beat==1 && d.elapsed==3600);
    assert(d.at(steps,true).x==steps[240].x/512.f);
    d.tick(113,true);
    assert(d.beat==2 && !d.elapsed);
}

int main() {
    static_assert(count(rooms)==44 && count(sites)==434 && count(hills)==94 && count(rings)==176);
    static_assert(count(bolts)==4 && count(steps)==482);
    hillsAndRings();
    groups();
    beats();
    std::puts("Verified 94 hills, 176 orbits, 163 regular and 982 switched pickups, and marker-driven coin poses.");
}
