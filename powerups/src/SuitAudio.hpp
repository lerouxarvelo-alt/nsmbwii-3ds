#pragma once
#include "SuitCore.hpp"
#include "sound/SoundId.h"

namespace outfit {
// Lookup only player requests. Native course objects, enemies, music,
// and unmodified player sounds pass through the normal sound engine.
struct Channel {
    unsigned bumps,impact;
    Form growth;
    // Native growth is queued one tick before the equipped model changes.
    // Same-slot switches skip that path, so they need their own cue.
    bool consumeGrowth(Form now) {
        bool played=growth!=Plain && growth==now;
        growth=Plain;
        return played;
    }
    void tick() {
        if(bumps)--bumps;
        if(impact)--impact;
    }
    void start(const Moves& m) {
        if(m.event==DrillHit)impact=5;
        if(m.mode!=Paddle)bumps=0;
    }
    bool suppress(const Moves& m,unsigned id) {
        // Gold starts these on the same tick as the injected input,
        // before the first Wii sound has been dispatched.
        if((m.mode==Spin || m.mode==Rise || m.sliding()) &&
           ((id>=SE_PLY_JUMP && id<=SE_PLY_JUMP_SS_HIGH) ||
            (id>=SE_PLY_2NDJUMP && id<=SE_PLY_3RDJUMP_SS)))return true;
        if(m.sliding() && (id==SE_PLY_QUAT || (id>=SE_PLY_SLIP && id<=SE_PLY_BRAKE_WATER)))return true;
        if((m.mode==Drill || m.mode==Land || impact) && id>=SE_PLY_ROLLING && id<=SE_PLY_HIP_ATTACK_M)return true;
        if(m.mode==Paddle) {
            if(id==SE_PLY_SWIM || id==SE_PLY_SWIM_KICK)return true;
            // Repeatedly holding Up beneath a solid tile can generate
            // another head hit every other frame. Re-arm on separation.
            if(id==SE_O_Block_HIT) {
                bool repeat=bumps!=0;
                bumps=8;
                return repeat;
            }
        }
        return false;
    }
};
inline bool floorStep(unsigned id) {
    return (id>=SE_PLY_FOOTNOTE_WOOD && id<=SE_PLY_FOOTNOTE_CARPET_L &&
         !(id>=SE_PLY_FOOTNOTE_ROCK_CLIMB && id<=SE_PLY_FOOTNOTE_ROCK_CLIMB_L) &&
         id!=SE_PLY_FOOTNOTE_WATER && id!=SE_PLY_FOOTNOTE_WATER_L) ||
           id==SE_PLY_FOOTNOTE_ROCK || id==SE_PLY_FOOTNOTE_ROCK_L;
}
inline bool floorLand(unsigned id) {
    return (id>=SE_PLY_LAND_DIRT && id<=SE_PLY_LAND_CARPET && id!=SE_PLY_LAND_WATER) ||
           id==SE_PLY_LAND_ROCK;
}
}
