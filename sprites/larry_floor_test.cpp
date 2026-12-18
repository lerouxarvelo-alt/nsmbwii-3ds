#define LARRY_FLOOR_HOST_TEST
#include "WiiLarryGate.hpp"
#include "WiiLarryJump.hpp"
#include <cassert>
#include <cstdio>

using namespace larry_floor;

static void closeTo(float a,float b,float e=.001f) {
    assert(std::fabs(a-b)<=e);
}
int main() {
    assert(still());
    for(unsigned i=0;i<5;++i) {
        assert(column(center(i))==i);
        closeTo(at(center(i)),flat);
        closeTo(top(i),flat);
        closeTo(future(i,100),flat);
        if(i)closeTo(center(i-1)+width(i-1)/2,center(i)-width(i)/2);
    }
    closeTo(top(5),flat);
    closeTo(future(5,100),flat);
    assert(column(496)==0 && column(848)==4);
    assert(column(559.99f)==0 && column(560.f)==1);
    assert(column(640.f)==2 && column(704.f)==3 && column(784.f)==4);
    motion.glow(.5f);motion.glow(.25f);closeTo(motion.shine,.5f);
    motion.glow(1.5f);closeTo(motion.shine,1.f);
    motion.release();
    for(int t=0;t<180;++t) {
        assert(motion.state==Motion::Start);
        assert(top(0)<=flat && top(1)>=flat);
        motion.advance();
    }
    motion.advance();
    assert(motion.state==Motion::Loop);
    for(unsigned t=0;t<3600;++t) {
        closeTo(top(0),top(2));closeTo(top(0),top(4));closeTo(top(1),top(3));
        closeTo(top(0)+top(1),-960.f);
        assert(top(0)<=-448.f && top(0)>=-512.f);
        assert(motion.spin<999.f && motion.spin>=0.f);
        if(t<360) {
            Motion stop=motion;
            stop.settle();
            unsigned k=0;
            do {
                float y=stop.top(0);
                stop.advance();
                assert(std::fabs(y-stop.top(0))<.57f);
            } while(stop.state!=Motion::Idle && ++k<370);
            assert(k<370);
            for(unsigned i=0;i<5;++i)closeTo(stop.top(i),flat);
        }
        motion.advance();
    }
    struct Item { const void* rect; } slots[5]={};
    int tags[6];
    for(unsigned i=0;i<5;++i)slots[i].rect=&tags[i];
    for(unsigned i=0;i<6;++i) {
        assert(chargeResult(0,true,&tags[i],slots)==0);
        assert(chargeResult(1,false,&tags[i],slots)==1);
        assert(chargeResult(1,true,&tags[i],slots)==(i==5));
    }
    assert(chargeResult(1,true,nullptr,slots)==1);
    using namespace larry_jump;
    assert(neighbor(0,486.f)==1 && neighbor(4,901.f)==3);
    for(unsigned j=1;j<4;++j) {
        assert(neighbor(j,center(j))==j-1);
        assert(neighbor(j,center(j)+.1f)==j+1);
    }
    // Predict with an independently stepped floor. Retain the point
    // before the first descending crossing as a second assertion.
    for(unsigned phase=0;phase<65536;phase+=182) {
        motion.angle=phase;
        for(unsigned j=0;j<5;++j)for(unsigned mode=0;mode<8;++mode) {
            const float player=(mode&1)?535.f:820.f;
            float x=center(j),y=top(j);
            Flight f=predict(x,y,player,mode&2,mode&4);
            assert(f.to==neighbor(j,player));
            assert(f.ticks>24 && f.ticks<110);
            assert(f.vy==5.5f+float((mode&2)!=0)+float((mode&4)!=0));
            closeTo(x+f.vx*f.ticks,center(f.to));
            float v=f.vy;
            Motion copy=motion;
            for(unsigned t=0;t<f.ticks;++t) {
                copy.advance();
                v-=.1875f;
                if(v<-4.f)v=-4.f;
                y+=v;
                if(t+1==f.ticks)assert(v<=0.f && y<=copy.top(f.to));
                else if(v<=0.f)assert(y>copy.top(f.to));
            }
        }
    }
    puts("floor, charge probes and 14,440 moving landing cases passed");
}
