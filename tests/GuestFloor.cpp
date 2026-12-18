#include "../modules/friends/GuestFloor.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

using guest_support::Floor;
static bool closeEnough(float a,float b){return std::fabs(a-b)<.001f;}

int main(){
    // Thrown across a static cap, descending by more than one tile probe.
    Floor f{20,103,24,98.5,false,false};
    f.line(0,100,100,48,8,12);
    assert(f.contact && f.height==100);
    // A passenger below a one-way surface must never teleport onto it.
    Floor under{20,99,24,96,false,false};
    under.line(0,100,101.3f,48,8,12);
    assert(!under.contact);
    // Center and shoulder tests use the same outside foot as ice tile probes.
    for(float sign : {-1.f,1.f}){
        Floor edge{56.5f*sign,96,57.5f*sign,91.5f,false,false};
        edge.line(0,100,100,48,8,12);
        assert(edge.contact && edge.height==94);
        Floor off{61.5f*sign,88,62*sign,87.8f,true,false};
        off.line(0,100,100,48,8,12);
        assert(!off.contact);
    }
    // The guest rides a descending cap, while a free body keeps falling.
    for(bool ride : {false,true}){
        Floor fall{0,100,0,99.8f,ride,false};
        fall.line(0,100,98.7f,48);
        assert(fall.contact==ride);
        if(ride)assert(closeEnough(fall.height,98.7f));
    }
    Floor rising{100,50,100,49.8f,true,false};
    rising.line(100,50,51.3f,16);
    assert(rising.contact && closeEnough(rising.height,51.3f));
    Floor solid{100,50,100,50,true,true};
    solid.line(100,50,48.7f,16);
    assert(!solid.contact);
    // Highest crossed line wins, regardless of iteration order.
    Floor overlap{100,51,102,47,false,false};
    overlap.line(100,49,49,48);
    overlap.line(100,50,50,16);
    overlap.line(100,47,47,48);
    assert(overlap.contact&&overlap.height==50);
    std::puts("Guest one-way caps, beveled edges, screw lift, descent and solid landing OK");
}
