#pragma once
#include "IceCore.hpp"
namespace rescue {
struct Point {unsigned short x,depth;};
struct Arena {unsigned short key;Point chest,spots[8];};
enum class Phase : unsigned char {Gather,Drop,Closed,Open,Award,Finished};
struct State {
    Phase phase;
    unsigned char mask,count;
    unsigned age;
    bool gathered(unsigned i) const {return ((mask>>i)&1)!=0;}
    bool open() const {return phase==Phase::Open||phase==Phase::Award;}
    int chestHeight() const {
        if(phase!=Phase::Drop)return 0;
        return int(104-(104*age*age)/(30*30));
    }
    void set(Phase next){phase=next;age=0;}
    template<class Host>
    void step(Host& host,const Arena& room,const ice::Box& player) {
        if(phase==Phase::Finished)return;
        ++age;
        if(phase==Phase::Gather){
            for(int j=0;j<8;++j){
                if(gathered(j))continue;
                const auto& pos=room.spots[j];
                const ice::Box zone={float(pos.x),-float(pos.depth)-10.f,10,20};
                if(!zone.touches(player))continue;
                mask|=1u<<j;
                host.collect(pos,++count);
            }
            if(count==8){host.finishEnemies();set(Phase::Drop);}
            return;
        }
        if(phase==Phase::Drop){
            if(age==30){host.land(room.chest);set(Phase::Closed);}
        }else if(phase==Phase::Closed){
            ice::Box box={float(room.chest.x),-float(room.chest.depth)-8.f,17,37};
            if(box.touches(player)){host.release(room.chest);set(Phase::Open);}
        }else if(phase==Phase::Open){
            if(age==60){host.showReward(room.chest);set(Phase::Award);}
        }else if(age>=90&&host.leave())set(Phase::Finished);
    }
};
}
