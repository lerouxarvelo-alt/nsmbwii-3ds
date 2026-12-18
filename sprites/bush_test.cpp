#include <cassert>
#include <cstdio>
#include "WiiBush.hpp"
#include "WiiBushData.hpp"

int main() {
    using namespace wii_bush;
    static_assert(sizeof(art)/sizeof(*art)==7 && sizeof(sites)/sizeof(*sites)==79);
    unsigned total=0,field[4]={},n=0;
    for(const auto& band:bands) {
        assert(band.first==total && band.limit>0);
        total+=band.limit;
        for(const auto& part:art[n++]) {
            assert(part.count>200 && part.bytes>0x4b80+36*part.count);
            assert(part.y>8 && part.y<40);
        }
    }
    assert(total==slots);
    for(const auto& t:turns) {
        const int length=t.c*t.c+t.s*t.s;
        assert(length>1073600000 && length<1073800000 && t.s>=-830 && t.s<=1);
    }
    for(const auto& s:sites) {
        assert(s.type<n);
        if(s.level==0x103) {
            assert(s.type<4 && !s.area && !s.zone);
            ++field[s.type];
        }
        const auto& band=bands[s.type];
        assert(s.visible(s.x,-float(s.bottom),410,246,band.radius));
        assert(!s.visible(s.x+320+band.radius+1,-float(s.bottom),640,384,band.radius));
        // Place the widest supported viewport with its left edge touching
        // each successive plant. No simultaneous pair can share a model.
        unsigned needed=0;
        for(const auto& other:sites)
            if(s.level==other.level && s.area==other.area && s.zone==other.zone &&
               s.type==other.type && other.x>=s.x && other.x-s.x<=640+2*band.radius)++needed;
        assert(needed<=band.limit);
    }
    assert(field[0]==25 && field[1]==13 && field[2]==6 && field[3]==1);
    std::puts("79 bushes, 45 in the pasture, all seven moving variants fit the camera pool.");
}
