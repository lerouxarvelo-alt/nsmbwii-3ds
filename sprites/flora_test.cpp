#include <cassert>
#include <cmath>
#include <cstdio>
#include "WiiFlora.hpp"
#include "WiiFloraData.hpp"
int main() {
    using namespace wii_flora;
    static_assert(active(0x104,0,0) && !active(0x104,0,1) && !active(0x104,1,0) &&
                  !active(0,0,0) && !active(0x103,0,0));
    static_assert(lawn[0].x==488 && lawn[3].x==536 && blooms[0].cell==5 &&
                  blooms[1].cell==6 && blooms[1].x==lawn[2].x);
    Motion m;
    m.reset();
    float left=0,right=0;
    for(unsigned t=0;t<3600;++t){
        m.advance(t%36==0,t%180==66);
        assert(std::abs(m.sway)<=1);
        for(unsigned i=0;i<4;++i) {
            const auto q=m.grass(lawn[i],i);
            assert(q.bottomLeft.x+16==q.bottomRight.x && q.bottomLeft.y==-400);
            assert(std::abs(q.bottomLeft.x-q.topLeft.x)<=1.001f);
        }
        for(unsigned i=0;i<2;++i) {
            Quad head,stem;
            m.flower(blooms[i],i,stem,head);
            const float cx=(head.topRight.x+head.bottomLeft.x)/2;
            const float cy=(head.topRight.y+head.bottomLeft.y)/2;
            float delta=cx-blooms[i].x;
            if(delta<left)left=delta;
            if(delta>right)right=delta;
            assert(std::abs(delta)<2.1f && cy>-392 && cy<-388);
            assert(std::abs((stem.topLeft.x+stem.topRight.x)/2-cx)<1);
            const float dx=head.topRight.x-head.topLeft.x;
            const float dy=head.topRight.y-head.topLeft.y;
            float side=std::sqrt(dx*dx+dy*dy);
            assert(side>12 && side<18.01);
            if(t%180==66)assert(side>17.9);
        }
    }
    assert(left<-1.8f && right>1.8f);
    m.reset();
    assert(!m.back && !m.age && m.pulse==0 && m.sway==0);
    std::puts("Wii 1-4 only, 3600 motion ticks, eight quads and both beat directions passed.");
}
