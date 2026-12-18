#pragma once
// These thresholds are animation frames in demo_castleA. Wii
// daKameckForCastleDemo_c keeps each broom effect active over its
// interval, checks the voice once, then starts two synchronized scores
// as it switches to demo_castleB at the end of the 283-frame clip.
namespace castle_audio {
static void tick(PlayerObject* owner,unsigned t) {
#if TWIN_AMBIENT && defined(WII_CASTLE_SOUNDS)
    const auto id=owner->getId();
    if(t>=283) {
        // Both scores contain two passes. Their own controls pan the
        // sound across the arena. Keep their source point centered.
        const Vec3f middle(672.f,-371.f,0);
        playSfxWhileCalled(wii_ambient::KamekFlyMagic,id,middle);
        playSfxWhileCalled(wii_ambient::KamekMagicStage,id,middle);
        return;
    }
    const Vec3f broom(744.f,-374.f,0);
    if(t<89)playSfxWhileCalled(wii_ambient::KamekBrake,id,broom);
    if(t==120)playSfx(wii_ambient::KamekNotice,broom,false);
    if(t>=229)playSfxWhileCalled(wii_ambient::KamekStart,id,broom);
#else
    (void)owner;
    (void)t;
#endif
}
} // namespace castle_audio
