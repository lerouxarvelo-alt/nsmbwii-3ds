#pragma once
// Include once in NSMB2.cpp after stockEnabled(). The existing native
// Flower hooks draw and collect tagged actors and clear tickets on deletion.
namespace wii_rewards {
struct Entry {
    unsigned short stage,area,x,y;
    outfit::Form form;
};
static constexpr Entry locations[]={
#include "RewardTable.hpp"
};
struct Orbit {
    unsigned short stage,area,x,y;
    unsigned low,high;
    outfit::Form form;
};
#define TWIN_ORBIT_REWARDS
static constexpr Orbit orbits[]={
#include "RewardTable.hpp"
};
#undef TWIN_ORBIT_REWARDS
// Old flat tables also compile as Orbit rows, leaving high and form
// zero. Refuse them before they disable all moving and roulette drops.
static_assert(!sizeof(orbits) || orbits[0].form != outfit::Plain,
              "Stale RewardTable.hpp. Regenerate tiles/rewards.py with this kit.");
#define TWIN_ROULETTE_REWARDS
static constexpr Entry wheels[]={
#include "RewardTable.hpp"
};
#undef TWIN_ROULETTE_REWARDS

static outfit::Form moving(unsigned key,unsigned area,const Vec3f& pos,bool roulette) {
    // The native t26 spawn is lower than its preview by about 9.57 px.
    // Accept its containing pixel only, and only with the roulette flag.
    // It remains an ordinary Flower in the three original Fire wheels.
    if(roulette) {
        for(const auto& e:wheels) {
            if(e.stage>key)break;
            if(e.stage==key && e.area==area &&
               pos.x==e.x && -pos.y>=float(e.y) && -pos.y<float(e.y+1))return e.form;
        }
        return outfit::Plain;
    }
    // t100 and t203 move with their parent pivot. The radius is invariant
    // under rotation, regardless of swing speed or a paused controller.
    for(const auto& e:orbits) {
        if(e.stage>key)break;
        if(e.stage!=key || e.area!=area)continue;
        const float dx=pos.x-e.x,dy=pos.y+e.y;
        const float rr=dx*dx+dy*dy;
        if(rr>=float(e.low) && rr<=float(e.high))return e.form;
    }
    return outfit::Plain;
}

static outfit::Form find(unsigned key,unsigned area,const Vec3f& pos,bool roulette=false) {
#if TWIN_CRYSTALS && TWIN_ICE
    if(wii_crystals::iceReward(key,area,pos))return outfit::Ice;
#endif
#if TWIN_RAIL_BLOCKS && TWIN_PROPELLER
    if(wii_rail::propeller(key,area,pos))return outfit::Propeller;
#endif
    if(roulette)return TWIN_ROULETTE ? moving(key,area,pos,true) : outfit::Plain;
    // USA Gold 0x3aa57c: block actor shifts the tile's upper left by (+8,-16).
    // 0x3aa33c -> 0x4343b8 -> 0x43345c -> 0x2934dc passes that position on.
    // Exact centers ensure adjacent and unrelated drops never match.
    for(const auto& e:locations) {
        if(e.stage>key)break;
        if(e.stage==key && e.area==area &&
           pos.x==16*e.x+8 && pos.y==-16*(e.y+1))return e.form;
    }
    return moving(key,area,pos,false);
}
}

// Final creation call inside ItemMgr::createItemBlock. This runs *after*
// Gold resolves Mushroom vs. advanced power-up for the current player.
mw_bl(0x0029358C)
ItemBase* wiiBlockReward(const ItemMgr* mgr,const Vec3f& pos,s64 sprite,ItemType type) {
#if TWIN_MOUNT
    if(riding::egg(pos,type))return nullptr;
#endif
#if TWIN_FRIENDS
    if(guest::passenger.release(pos))return nullptr;
#endif
    auto* item=mgr->createItem(pos,sprite,type);
    if(!item || type!=ItemType::cFlower || !stockEnabled())return item;
    const unsigned key=campaign::levelKey();
    auto* stage=StageInfo::instance();
    if(!key || !stage)return item;
    // Gold 0x293550..0x29356c packs SpawnInfo::isInRouletteBlock at bit 29.
    const auto f=wii_rewards::find(key,stage->area,pos,(sprite & (1u<<29))!=0);
#ifdef TWIN_DEBUG
    campaign::trace("block",key,(unsigned(stage->area)<<8)|unsigned(f),unsigned(pos.x),unsigned(-pos.y));
#endif
    if(f==outfit::Plain || (f==outfit::Ice&&!TWIN_ICE) ||
        (f==outfit::Penguin&&!TWIN_PENGUIN) || (f==outfit::Propeller&&!TWIN_PROPELLER))return item;
    const int id=item->getId().getValue();
    // Preserve the player's reserve slot and its release animation. Never
    // evict a different actor if every ticket is already in use.
    pocket.forget(id);
    for(auto& t:pocket.falling)if(t.form==outfit::Plain) {
        t={id,f};
        break;
    }
    return item;
}
