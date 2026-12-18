#pragma once

#include "WiiSea.hpp"
#include "actors/ActorCollision.h"
#include "collider/ActorCollisionCheck.h"
#include "math/RNG.h"

namespace wii_sea {

static bool owns(const ActorBase* a, Kind kind) {
    return a && marked(campaign::levelKey(), a->spriteData2, kind);
}

// Gold WaterStream tests Output::cOnGround on Unira, as the Wii jet
// tests the foot sensor of daEnUnizoo. Avoid pointers to released actors.
static void settle(ActorBase* a, bool onFloor) {
    auto& output = static_cast<ActorCollision*>(a)->collisionCheck.getOutput();
    // Output provides a read-only bit test, so update its low byte in place.
    auto& flags = *reinterpret_cast<u8*>(&output);
    static_assert(ActorBgCollisionCheck::Output::cOnGround == 0, "Gold foot mask");
    if (onFloor) {
        a->spriteData2 |= settled;
        flags |= 1;
    } else {
        a->spriteData2 &= ~settled;
        flags &= ~1;
    }
}

static School schools[16];
static void rememberCenter(ActorBase* a) {
    reinterpret_cast<void(*)(ActorBase*)>(0x00426e28)(a);
}

static void formation(ActorBase* a) {
    bool large;
    if (owns(a, Group)) {
        const unsigned tag = a->spriteData2;
        const auto part = schools[(tag >> 18) & 15].next(tag, [](unsigned n) {
            return randU32(n);
        });
        // Gold has already centered this fish in its editor cell.
        a->position.x += part.center.x - 8;
        a->position.y += part.center.y + 8;
        a->lastPosition = a->position;
        rememberCenter(a);
        // The native Swim initializer below reads this field once.
        a->spriteData1 = (a->spriteData1 & ~0xf000u) | (part.speed << 12);
        reinterpret_cast<u8*>(a)[0x109d] = part.speed;
        large = part.large;
    } else if (owns(a, Fish)) {
        large = (a->spriteData2 & 1) != 0;
    } else return;

    // One shared model as on Wii. Keep the full native patrol, chase,
    // turn and ice states even on large fish.
    if (large) {
        a->scale = Vec3f(1.5f, 1.5f, 1.5f);
        a->aCollisionCheck.info.halfSize = Vec2f(10.f, 10.f);
        a->centerOffset.y = 10.f;
        a->deathEffectType = 2;
        reinterpret_cast<void(*)(ActorBase*, const Vec3f*)>(0x00428600)(a, &a->scale);
    }
}

static void moveUrchin(ActorBase* a, float* axis) {
    if (!owns(a, Urchin)) {
        reinterpret_cast<void(*)(ActorBase*, float*)>(0x003c2904)(a, axis);
        return;
    }
    if (grounded(a)) { settle(a, true); return; }
    auto* p = reinterpret_cast<u8*>(a);
    auto* limits = reinterpret_cast<float*>(p + 0x1090);
    auto& target = *reinterpret_cast<unsigned*>(p + 0x10a4);
    *axis = advance(*axis, limits[1], limits[0], target);
    a->direction = static_cast<Direction>((axis == &a->position.y ? 2u : 0u) + target);
}
} // namespace wii_sea

// USA Gold. Calls are unconditionally chained outside tagged Wii records.
mw_bl(0x004288a8)
void wiiSeaSwim(ActorBase* a) {
    if (a->profileId == ProfileId::Pukupuku) wii_sea::formation(a);
    reinterpret_cast<void(*)(ActorBase*)>(0x0042737c)(a);
}

mw_b(0x003c2fc4)
void wiiSeaSpines(ActorCollisionCheckMgr* mgr, ActorCollisionCheck* check) {
    if (check && wii_sea::owns(check->owner, wii_sea::Urchin))
        check->info.halfSize = Vec2f(16.f, 16.f);
    mgr->addToList(check);
}

mw_bl(0x003c2fe8)
void wiiSeaHorizontal(ActorBase* a, float* x) { wii_sea::moveUrchin(a,x); }

mw_bl(0x003c33a4)
void wiiSeaVertical(ActorBase* a, float* y) { wii_sea::moveUrchin(a,y); }
