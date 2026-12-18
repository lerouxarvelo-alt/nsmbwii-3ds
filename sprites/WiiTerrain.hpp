#pragma once
// Include once in NSMB2.cpp after Campaign.hpp and call wii_terrain::apply(p,now)
// in iceFrame as soon as contact(p) returns. USA Gold only.
namespace wii_terrain {
struct Band {
    unsigned short left,right,top;
    signed char slope,rate;
};
struct Room {
    unsigned short key,area,first,limit;
};
#include "WiiSlopes.hpp"

// A belt displacement is independent of the player's running speed. Scale
// Wii rate 5 to 3 px/frame, and project it onto the native walkable slope.
static float drift(unsigned key,unsigned area,float x,float depth) {
    for(const auto& room:rooms) {
        if(room.key>key)break;
        if(room.key!=key || room.area!=area)continue;
        for(unsigned i=room.first;i<room.limit;++i) {
            const Band& q=bands[i];
            if(q.left>x)break;
            if(x>=q.right)continue;
            float floor=q.top;
            float factor=.5f;
            if(q.slope) {
                const int width=q.right-q.left;
                const float phase=q.slope>0?x-q.left:q.right-x;
                floor+=phase*(width==16?1.f:width==32?.5f:.25f);
                factor=width==16?.35355f:width==32?.44721f:.48507f;
            }
            // Foot sensors can straddle two neighboring slope cells.
            const float tolerance=q.slope?7.f:3.f;
            if(depth>=floor-tolerance && depth<=floor+tolerance)
                return q.rate*factor;
        }
        break;
    }
    return 0;
}

static void apply(PlayerObject* p,const outfit::Contact& c) {
    const unsigned key=campaign::levelKey();
    if(!key || !c.floor || c.blocked || c.swim || c.head || c.dy>1.5f)return;
    auto* stage=StageInfo::instance();
    if(!stage)return;
    const float dx=drift(key,stage->area,p->position.x,-p->position.y);
    if((dx>0 && !c.right)||(dx<0 && !c.left)) {
        // Gold ActorBase::preExecute 0x430a38..6c consumes and clears
        // this carrier delta before the next player collision resolution.
        p->posDelta.x+=dx;
    }
}

static bool controlled(unsigned key,unsigned area) {
    // Only the five Wii tilt girders use manual control. All other
    // native seesaws and the wobble rocks use their own weight response.
    return (key==0x0102 && area<2)||(key==0x0204 && area==1);
}
static int angle(int current,bool up,bool down) {
    if(up==down)return current;
    // The native limit for setting zero is index 0 at Gold 0x57c4a0.
    // Gold's weight impulse caps at 0x7f0000 per frame.
    const int limit=0x18000000;
    const int tick=0x01000000;
    if(up)return current>=limit-tick?limit:current+tick;
    return current<=tick-limit?-limit:current-tick;
}
}

// LiftSeeSaw::onExecute updates its physics first, then builds the model at
// this call. The subsequent 0x1e8a60..74 passes the very same rotation.z
// to the moving floor collider. Forward the original call in every mode.
mw_bl(0x001e8a5c)
void wiiTiltPlatform(ActorBase* lift) {
    unsigned key=campaign::levelKey();
    if(key) {
        auto* stage=StageInfo::instance();
        if(stage && wii_terrain::controlled(key,stage->area)) {
            auto* pad=campaign::controller();
            unsigned held=pad?campaign::at<unsigned>(pad,0x110):0;
            lift->rotation.z=wii_terrain::angle(lift->rotation.z,
                                                held&campaign::Up,held&campaign::Down);
        }
    }
#ifdef WII_TERRAIN_HOST
    hostUpdateModel(lift);
#else
    reinterpret_cast<void(*)(ActorBase*)>(0x001e8118)(lift);
#endif
}
