#pragma once
#include "WiiLarryFloor.hpp"

// Gold checks for an obstruction at Larry's feet 40, 56 and 72 units
// ahead, including the tops of the custom plinths. Wii's charge in
// 0x800ac714..44 uses its timer and facing. A plinth is not a veto.
namespace larry_floor {
template<class B>
static int chargeResult(int hit, bool inArena, const void* found, const B (&floor)[5]) {
    if(hit && inArena && found)
        for(const auto& item:floor)if(item.rect==found)return 0;
    return hit;
}
#ifndef LARRY_FLOOR_HOST_TEST
mw_bl(0x003b91e8)
mw_bl(0x003b9218)
mw_bl(0x003b9248)
int chargePoint(void* query,u32* out,const Vec2f* point) {
    using Native=int(*)(void*,u32*,const Vec2f*);
    int hit=reinterpret_cast<Native>(0x004af23c)(query,out,point);
    if(!hit || !out || !ready)return hit;
    // The native hit record stores a collider pointer after two words.
    return chargeResult(hit,active(),reinterpret_cast<const void*>(out[2]),bodies);
}
#endif
} // namespace larry_floor
