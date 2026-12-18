#pragma once
#include "WiiReefStar.hpp"
#include "actors/ActorBase.h"
#include "collider/ActorCollisionCheck.h"
#include "course/Course.h"

// USA Gold CollectionCoin, after the launch position has been saved and
// before registration. This overload takes the collision mask in r3.
mw_bl(0x003358B8)
void wiiReefStarSet(ActorCollisionCheck* check, ActorBase* actor,
                    const ActorCollisionCheck::CollisionData* data, unsigned mask) {
    using Set = void (*)(ActorCollisionCheck*, ActorBase*,
                         const ActorCollisionCheck::CollisionData*, unsigned);
    reinterpret_cast<Set>(0x004366E8)(check, actor, data, mask);
    const unsigned key = campaign::levelKey();
    if (key != 0x104 || actor->profileId != ProfileId::CollectionCoin || actor->spriteData2)
        return;
    const auto* room = StageInfo::instance();
    if (!room) return;
    wii_reef_star::align(key, room->area, room->zone, actor->spriteData1,
                         actor->position.x, actor->position.y, check->info.centerOffset.y);
}
