#pragma once

// Gold's regular and large launchers enter modes 1 and 0. The retained
// mode 2 reads the moving Wii sprite's exact field layout at 0x25b994.
// It sets up a variable-height native model and rectangle, dispatches
// 0x25b790 for movement/firing and uses the normal Bullet Bill manager.
namespace wii_blaster {
constexpr unsigned marker=0x57424c32;

static bool marked(const ActorBase* actor) {
    if(actor->spriteData2!=marker)return false;
    const unsigned level=campaign::levelKey();
    return level==0x0702 || level==0x0704 || level==0x0716;
}
}

// At this point KillerHoudai::onCreate has written the default mode,
// cooldown and projectile limit. r1 points to the limit at actor+0x16b8.
// The displaced instruction reads the mode from actor+0x16a8.
mw_pre(0x0025c940)
void wiiBlasterSelect(unsigned, u8* limit) {
    auto* actor=reinterpret_cast<ActorBase*>(limit-0x16b8);
    if(!wii_blaster::marked(actor))return;
    *reinterpret_cast<u32*>(limit-0x10)=2;
#ifdef TWIN_DEBUG
    campaign::trace("blaster",unsigned(actor->position.x),unsigned(-actor->position.y),
                    actor->spriteData1,actor->spriteData2);
#endif
}

// The unused moving mode constructs its initial bounds with the upper
// edge first. Its update then sends the lower edge first to setBounds,
// leaving the upper face at the floor. Swap Y only on marked launchers.
mw_bl(0x0025b908)
void wiiBlasterBounds(RectCollider* solid, const Vec2f& a, const Vec2f& b) {
    auto* actor=reinterpret_cast<ActorBase*>(reinterpret_cast<u8*>(solid)-0x1100);
    if(wii_blaster::marked(actor) && a.y<b.y)
        solid->setBounds(Vec2f(a.x,b.y),Vec2f(b.x,a.y));
    else solid->setBounds(a,b);
}
