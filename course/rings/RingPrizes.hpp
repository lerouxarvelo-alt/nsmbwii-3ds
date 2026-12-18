#pragma once

// Include after stockEnabled() and the native reserve hooks' pocket.
// Preserve the game's decision to award a life instead of a power-up.
namespace wii_ring {
struct Choice {u16 key; u8 area,zone; outfit::Form form;};
static constexpr Choice choices[]={
#include "RingTable.hpp"
};

static outfit::Form lookup(unsigned key,u8 area,u8 zone) {
    for(const auto& entry:choices) {
        if(entry.key>key)break;
        if(entry.key==key && entry.area==area && entry.zone==zone)return entry.form;
    }
    return outfit::Plain;
}

static bool enabled(outfit::Form f) {
    return (f==outfit::Ice && TWIN_ICE) ||
           (f==outfit::Propeller && TWIN_PROPELLER) ||
           (f==outfit::Penguin && TWIN_PENGUIN);
}
}

// Gold USA. This is ItemMgr::createItemRedRing's final actor creation
// call, so its native drop position, animation, sound and owner are intact.
mw_bl(0x0029372c)
ItemBase* twinRingPrize(const ItemMgr* mgr,const Vec3f& pos,s64 sprite,ItemType type) {
    auto* item=mgr->createItem(pos,sprite,type);
    if(!item || type!=ItemType::cFlower || !stockEnabled() ||
       ((sprite>>16)&3)!=0)return item;
    const auto key=campaign::levelKey();
    auto* stage=StageInfo::instance();
    auto* players=PlayerMgr::instance();
    if(!key || !stage || stage->mode || !players || players->numPlayers()!=1)return item;
    const auto f=wii_ring::lookup(key,stage->area,stage->zone);
    if(!wii_ring::enabled(f))return item;
    const int id=item->getId().getValue();
    pocket.forget(id);
    for(auto& gift:pocket.falling)if(gift.form==outfit::Plain) {
        gift={id,f};
#ifdef TWIN_DEBUG
        campaign::trace("ring",key,stage->area,stage->zone,unsigned(f));
#endif
        break;
    }
    return item;
}
