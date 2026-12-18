#pragma once

// Included by the Gold player adapter after Campaign.hpp and the actor headers.
namespace tower {

static void tick(PlayerObject* player) {
    // The second area's flat Larry arena omits the three castle platforms.
    // Other stages and Gold's own Larry fight retain their original key.
    if (!player || campaign::levelKey() != 0x116u) return;
    auto* stage = StageInfo::instance();
    auto* actors = CourseActorMgr::instance();
    if (!stage || stage->area != 1 || !actors) return;

    auto* key = actors->searchByProfileId(ProfileId::CastleBossKey);
    if (!key || key->profileId != ProfileId::CastleBossKey ||
        *reinterpret_cast<const u32*>(key) != 0x005ACFF8u ||
        !(key->position.x >= 640.f && key->position.x <= 704.f)) return;

    // Gold USA writes the float at +0x1084 when the key rises (0x2912FC)
    // and starts hovering (0x291290). Both the descent and the idle update
    // use that height. The floor lies at -496. Let the original key fall,
    // handle contact, play the fanfare and report the normal exit itself.
    float& target = *reinterpret_cast<float*>(reinterpret_cast<u8*>(key) + 0x1084);
    if (target < -300.f && target > -440.f) {
#ifdef TWIN_DEBUG
        campaign::trace("tower-key", campaign::levelKey(), unsigned(stage->area),
                        unsigned(key->position.x), unsigned(-target));
#endif
        target = -456.f;
    }
}

}
