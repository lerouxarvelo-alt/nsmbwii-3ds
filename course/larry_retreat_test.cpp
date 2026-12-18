// c++ -std=c++14 -O2 larry_retreat_test.cpp -o retreat && ./retreat
#define HOST_LARRY_RETREAT
#include "WiiLarryRetreat.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace larry_retreat;
static bool equal(float a,float b) { return std::abs(a-b)<.0002f; }

static void simulate(int startX,float startY,bool left,bool stomp,int remaining) {
    Retreat r={};
    r.begin(32,float(startX),startY,left,stomp);
    assert(r.actor==32 && r.clip==(stomp?Flatten:Damage));
    if(stomp) {
        assert(equal(r.scaleY,.7f));
        for(unsigned i=1;i<=34;++i) {
            assert(r.step(false)==Silent);
            if(i<=collapse)assert(equal(r.scaleY,.7f));
            assert(equal(r.y,startY));
        }
    }
    assert(r.clip==Damage && equal(r.scaleY,1.2f));
    int toss=0;
    while(r.clip!=Down) {
        Cue c=r.step(false);
        ++toss;
        assert(c==(r.clip==Down?FirstImpact:Silent));
        if(toss==18)assert(r.clip==Damage);
        if(toss==19)assert(r.clip==Fall);
        assert(toss<120);
    }
    assert(equal(r.y,floorY) && equal(r.x,float(startX)));
    assert(r.left==left);
    assert(r.rotationY()==(left ? -0x28000000 : 0x28000000));
    for(int i=1;i<=101+260+remaining;++i) {
        assert(r.step(false)==(i==30 ? SecondImpact : i==48 ? LastImpact : Silent));
        assert(r.clip==Down && r.frame<=61.f);
    }
    int tick=60,once=0,end=0;
    for(unsigned i=0;i<250 && tick>0;++i) {
        if(tick==60)++once;
        --tick;
        Cue cue=r.step(tick==59);
        tick=waitBeforeExit(r.afterBonus,tick);
        if(i==37)assert(cue==WakeUp);
        else if(i==118)assert(cue==Land);
        else if(i==139)assert(cue==Jump);
        else assert(cue==Silent);
        if(i>=126)assert(!r.left);
        int target=left ? -0x2800 : 0x2800;
        if(left && i>126)target+=int(i-126)*0x800;
        if(target>0x2800)target=0x2800;
        assert(r.rotationY()==target*65536);
        if(i>=139)assert(r.rotationY()==0x28000000);
        if(i>139)assert(r.x>startX);
        if(i>=185)assert(r.y>floorY);
        ++end;
    }
    assert(once==1 && tick==0 && end==200);
    assert(r.x>=865.f && r.clip==Escape);
    for(int i=0;i<40;++i)r.step(false);
    assert(r.x>=928.f);
    assert(r.frame<=80.f);
    float x=r.x;
    r.step(false);
    assert(r.x==x);
    r.begin(48,620.f,floorY,true,true);
    assert(r.actor==48 && r.clip==Flatten && r.afterBonus==0);
}

int main() {
    assert(opening(0x605a3c)==Flatten);
    assert(opening(0x605a60)==Damage);
    assert(opening(0x605a84)==Damage);
    assert(opening(0x605aa8)==Damage);
    assert(opening(0x605a18)==Inactive);
    assert(opening(0x605acc)==Inactive);
    assert(jump(798).speedX==3.5f);
    assert(jump(735).speedX==3.75f);
    assert(jump(672).speedX==4.25f);
    assert(jump(609).speedX==5.f);
    assert(jump(610).gravity==-.187f);
    for(int i=568;i<=776;++i)
        for(int left=0;left<2;++left)
            for(int stomp=0;stomp<2;++stomp) {
                simulate(i,floorY,left,stomp,0);
                simulate(i,floorY+104.f,left,stomp,90);
            }
    std::puts("Larry retreat and demo handoff timing OK");
}
