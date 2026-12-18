#include "WiiIceSnakeData.hpp"
#include <cassert>
#include <cmath>

using namespace wii_snake;

int main() {
    static_assert(sizeof(shine)==8192 && sizeof(create)==76 && sizeof(ridden)==11);
    static_assert(sizeof(routes)/sizeof(*routes)==2);
    for(auto& r:routes) {
        assert(r.links==18 && r.count==(r.zone==1?218:310));
        Train t{}; t.start(r);
        for(unsigned i=0;i<180;++i)assert(!t.advance());
        assert(!t.step && t.phase==Phase::Idle);
        t.ride();
        unsigned steps=0, age=0;
        while(t.phase==Phase::Move) {
            assert(age++<4000);
            auto before=t.link(0);
            if(t.advance())++steps;
            auto after=t.link(0);
            assert(std::abs(before.x-after.x)+std::abs(before.y-after.y)<1.41f);
            for(unsigned i=1;i<poolSize;++i) {
                auto prev=t.link(i-1), link=t.link(i);
                if(!link.active) {assert(i==r.links);continue;}
                assert(link.solid && prev.solid);
                assert(std::abs(link.x-prev.x)+std::abs(link.y-prev.y)<=16.01f);
            }
        }
        assert(t.phase==Phase::Shake && steps==r.count-r.links);
        assert(age==steps*(r.zone==1?16:12));
        for(unsigned k=0;k<60;++k)t.advance();
        assert(t.phase==Phase::Drop && !t.link(17).solid && t.link(16).solid);
        for(unsigned k=0;k<8;++k)t.advance();
        assert(!t.link(16).solid && t.link(15).solid);
        for(unsigned k=0;k<360;++k)t.advance();
        assert(t.phase==Phase::Done && !t.link(0).active);
    }
}
