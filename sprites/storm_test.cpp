#include "WiiStorm.hpp"
#include <cassert>
#include <cstdio>

int main() {
    using namespace wii_storm;
    Weather w{};
    w.reset();
    constexpr unsigned flags=0x45000002;
    int spans[3]{};
    float sum=0;
    for(int n=0;n<726;++n) {
        ++spans[w.phase];
        float wind=w.advance(flags);
        assert(wind>=0 && wind<=.601f);
        if(n==0 || n==240)assert(wind==.6f);
        if(n==520)assert(wind<.01f);
        if(n==725)assert(wind>=.099f && wind<=.101f);
        sum+=wind;
    }
    assert(spans[Warning]==182 && spans[Gust]==242 && spans[Calm]==302);
    assert(w.phase==Gust && w.age==0);
    assert(sum>170 && sum<220);
    assert(Drift::force(.1f)==0 && Drift::force(.19f)<.00001f);
    Drift d{};
    float normal=0;
    for(int n=0;n<10;++n)d.advance(.6f,true,false,false,false,normal);
    float walk=d.velocity;
    assert(walk>.92f && walk<.94f);
    d.advance(.6f,true,true,false,false,normal);
    assert(d.velocity>.75f && d.velocity<.77f);
    d.advance(.6f,true,false,false,true,normal);
    assert(d.velocity==0);
    for(int n=0;n<15;++n)d.advance(.6f,false,false,false,false,normal);
    assert(d.velocity>1.68f && d.velocity<1.70f && normal==0);
    d.advance(.6f,true,false,false,false,normal);
    assert(normal>1.68f && normal<1.70f && d.velocity<walk);
    d.advance(.1f,true,false,false,false,normal);
    assert(d.velocity==0);
    assert(relevant(0x204,0,512) && !relevant(0x204,1,512));
    assert(!relevant(0x204,0,8224) && !relevant(0,0,512));
    std::printf("2-4 wind follows %d gust, %d calm and %d warning updates\n",
                spans[Gust],spans[Calm],spans[Warning]);
}
