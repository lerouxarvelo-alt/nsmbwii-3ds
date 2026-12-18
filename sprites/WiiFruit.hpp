#pragma once
#include "WiiFruitData.hpp"

namespace riding {
// Local fruit targets never reach the game's actor table. Their tags are
// distinguishable from an invalid (-1) actor and from course actor handles.
enum class EggPrize : unsigned char {
    Life=7, Mushroom=8, Fire=9, Ice=14, Propeller=21
};

// Converted suit actors all use the same underlying Gold flower. Resolve
// the actual suit first. Gold-only advanced suits retain their 1-Up.
enum class Diet : unsigned char {Small,Super,Fire,Ice,Full};
constexpr EggPrize berryPrize(Diet suit) {
    return suit==Diet::Small ? EggPrize::Mushroom :
           suit==Diet::Super ? EggPrize::Fire :
           suit==Diet::Fire ? EggPrize::Ice :
           suit==Diet::Ice ? EggPrize::Propeller : EggPrize::Life;
}

// A progress number shares the graphics of a score popup. It never
// goes through ScoreMgr, even on the fifth fruit.
template<class Counter,class Position>
static void showBerry(Counter* hud,const Position& at,unsigned first,unsigned note) {
    if(hud && note>=1 && note<=5)hud->show(at,first+note-1,0,false);
}

struct FruitBook {
    static constexpr unsigned count=sizeof(berries)/sizeof(berries[0]);
    static constexpr int base=-1024;
    static int id(unsigned i){return base+int(i);}
    static bool tagged(int handle){return handle>=base && handle<base+int(count);}
    bool eaten[count];
    unsigned chain;

    static bool available(unsigned key) {
#if TWIN_POKEY
        if(key==wii_pokey::room)return true;
#endif
        for(const auto& p:berries)if(p.key==key)return true;
        return false;
    }
    bool alive(int handle)const {
        return tagged(handle) && !eaten[handle-base];
    }
    bool find(unsigned key,unsigned area,const ice::Box& sensor,ice::Target& out)const {
        for(unsigned i=0;i<count;++i) {
            auto& q=berries[i];
            if(q.key!=key || q.area!=area || eaten[i])continue;
            ice::Box box{float(q.x),-float(q.y)-8,8,16};
            if(!box.touches(sensor))continue;
            out={id(i),ice::Kind::Rooted,box};
            return true;
        }
        return false;
    }
    unsigned eat(int handle) {
        if(!alive(handle))return 0;
        eaten[handle-base]=true;
        unsigned note=++chain;
        if(note==5)chain=0;
        return note;
    }
};
} // namespace riding
