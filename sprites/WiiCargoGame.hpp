#pragma once
#if TWIN_FLOES
#include "WiiFloe.hpp"
#endif
#include "WiiCargo.hpp"
#include "course/CourseActorMgr.h"
#include "course/ProfileId.h"
#include "collider/BgCollision.h"

// Gold's LiftRail has a single ride line.
// Its current and previous origins are exactly the values used by the
// player. The bounds box is swept, so adding its width would count the
// same movement twice. The width field is in tiles, encoded minus two.
namespace wii_cargo {
template<class World> int support(World& w,ice::Block& b,float dy) {
    if(!campaign::levelKey())return 0;
    auto* mgr=CourseActorMgr::instance();
    if(!mgr)return 0;
    Contact best{};
#if TWIN_FLOES
    wii_floe::decks([&](float x,float y,float lastX,float lastY,float half,unsigned layer){
        if(layer==w.layer)best.test({x,-y,lastX,-lastY,half},b,dy);
    });
#endif
    unsigned seen=0;
    {
        const auto kind=ProfileId::LiftRail;
        for(auto* a=mgr->searchByProfileId(kind);a && seen<48;
            a=mgr->searchByProfileId(kind,a)) {
            ++seen;
            if(!a->isActorActive() || !a->doExecute || a->layer!=w.layer ||
               a->isDeleteRequested() || a->deleteLater ||
               ice::absval(b.body.x-a->position.x)>204.f ||
               ice::absval(b.body.y-a->position.y)>22.f)continue;
            auto* line=reinterpret_cast<BgCollision*>(reinterpret_cast<u8*>(a)+0x1068);
            if(line->getOwner()!=a || line->isInactive())continue;
            auto& origin=line->getFollowArg();
            if(origin.positionPtr!=&a->position || origin.prevPositionPtr!=&a->lastPosition)continue;
            best.test({line->getPosX(),line->getPosY(),line->getPosPrevX(),line->getPosPrevY(),
                       float(((a->spriteData1&15)+2)*8)},b,dy);
        }
    }
    return best.resolve(w,b);
}
}
