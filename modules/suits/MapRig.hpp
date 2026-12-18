#pragma once
mw_bl(0x002C85AC)
void iceMapMatrix(MarioModel* rig,const Mtx34* m) {
    if(!rig || !m)return;
    rig->setBaseMtx(m);
    if(session || !ScCourseSelect::instance)return;
    const Form visible=rig->curPowerupId==Powerup::cFire?retained:outfit::Plain;
    if(mapRig!=rig || mapMoves.form!=visible) {
        mapPlay.reset();
        mapMoves.reset(visible);
    }
    mapRig=rig;
    wardrobe.dress(rig,visible);
    if(visible==outfit::Plain)return;
    ++mapPlay.tick;
    const auto a=rig->currAnimId;
    mapMoving=a==AnimId::cWalk || a==AnimId::cRun || a==AnimId::cB_Dash;
    mapMoves.walk+=mapMoving?3.75f:0.f;
    if(mapMoves.walk>=60.f)mapMoves.walk-=60.f;
    if(visible==outfit::Propeller) {
        mapMoves.rotor=(mapMoves.rotor+(mapMoving?2550u:850u))&65535u;
        wardrobe.rotor(mapMoves.rotor);
    }
}

// A body may change size during growth, a hit, or the map handoff.
// Require a live complete skeleton before making any of the 15 writes.
static bool poseReady(const MarioModel& rig,SkeletalModelWrapper* body) {
    if(!body || !body->getModel())return false;
    const int count=body->getBoneCount();
    if(count<15)return false;
    unsigned used=0;
    for(int j=7;j<22;++j) {
        const int id=rig.boneIdxs[j];
        if(id<0 || id>=count || id>=22 || (used&(1u<<id)))return false;
        used|=1u<<id;
    }
    return true;
}
static void mapBody(AnimBlendingCalcRatio* blend,SkeletalModelWrapper* body) {
    if(!ScCourseSelect::instance || !mapRig || !body || &mapRig->blendCalc!=blend ||
       !outfit::suit(mapMoves.form) || mapRig->curPowerupId!=Powerup::cFire || !poseReady(*mapRig,body))return;
    wardrobe.fit(*mapRig,*body);
    auto anim=mapRig->currAnimId;
    unsigned at=mapPlay.phase(anim);
    // The native map controls all node travel, entry jumps, celebrations
    // and pipe warps. Only apply Penguin's authored stance and run cycle.
    auto stage=poses::Native;
    if(mapMoves.form==outfit::Penguin && (mapMoving || anim==AnimId::cWaitSelect ||
       anim==AnimId::cWait || anim==AnimId::cWait2 || anim==AnimId::cWait3)) {
        const auto sample=outfit::choose(mapMoves,mapMoving?AnimId::cWalk:AnimId::cWait,at,false,false,false);
        outfit::pose(mapMoves,*mapRig,*body,sample);
        stage=sample.stage;
    }
    mapPlay.settle(stage,*mapRig,*body);
}

// Request Mega models with the course resources. Loading them at title
// time can run the graphics setup before textures are available. Normal
// course teardown owns and unloads all three RES_LOAD_MODE_COURSE files.
mw_bl(0x002E3AE4)
void iceCourseForms() {
    mapRig=nullptr;
    auto* resources=ResourceMgr::instance;
    auto* names=reinterpret_cast<const sead::SafeString*>(0x0061e0f4);
    if(resources)for(int i=0;i<3;++i) {
        if(!resources->getResource(names[i]))
            resources->loadFile2(names[i],0x20000,0x30000,0x20000,false,*reinterpret_cast<const sead::SafeString*>(0x006032f0));
    }
    for(int i=0;i<2;++i)prize::Item::fetch(resources,i);
#if TWIN_ROULETTE
    wii_roulette::fetch(resources);
#endif
#if TWIN_BLAST
    houses::BlastRoom::fetch(resources);
#endif
#if TWIN_EXCLUSIVES
    exclusive::load(resources);
#endif
#if TWIN_RESCUE
    rescue::Game::load(resources);
#if TWIN_PATROL_GOOMBA
    patrol_goomba::fetch(resources);
#endif
#if TWIN_FRIENDS
    guest::fetch(resources);
#endif
#endif
#if TWIN_MOUNT
    riding::Model::fetch(resources);
    riding::Orchard::fetch(resources);
#endif

#if TWIN_TILT_PLATFORMS
    wii_tilt::fetch(resources);
#endif
#if TWIN_POW_BLOCKS
    wii_pow::fetch(resources);
#endif
#if TWIN_LAVA_JETS
    wii_lava::fetch(resources);
#endif
#if TWIN_PALMS
    wii_palms::fetch(resources);
#endif
#if TWIN_POKEY
    wii_pokey::fetch(resources);
#endif
#if TWIN_GEYSERS
    wii_geyser::fetch(resources);
#endif
    #if TWIN_PIPES
    wii_pipe::fetch(resources);
#endif
#if TWIN_TOWER_BLOCKS
    wii_tower::fetch(resources);
#endif
#if TWIN_FLYING_LIFTS
    wii_flying::fetch(resources);
#endif
#if TWIN_GUIDE_RAILS
    wii_guide::fetch(resources);
#endif
#if TWIN_ROTORS
    wii_rotor::fetch(resources);
#endif
#if TWIN_SIGNS
    wii_sign::fetch(resources);
#endif
#if TWIN_LARRY_BLOCKS
    larry_blocks::fetch(resources);
    castle_larry::fetch(resources);
#endif
#if TWIN_WAKAME
    wii_wakame::fetch(resources);
#endif
#if TWIN_WATER_ART
    wii_water::fetch(resources);
#endif
#if TWIN_BUSHES
    wii_bush::fetch(resources);
#endif
#if TWIN_ROLLING_HILLS
    wii_hills::fetch(resources);
#endif
#if TWIN_BOLT_MUSHROOMS
    wii_bolts::fetch(resources);
#if TWIN_CAPS
    wii_caps::fetch(resources);
#endif
#endif
#if TWIN_ICICLES
    wii_icicle::fetch(resources);
#endif
#if TWIN_FLOES
    wii_floe::fetch(resources);
#endif
#if TWIN_ICE_SNAKE
    wii_snake::fetch(resources);
#endif
#if TWIN_CRYSTALS
    wii_crystals::fetch(resources);
#endif
#if TWIN_BEAMS
    wii_beam::fetch(resources);
#endif
#if TWIN_PIPE_HILLS
    wii_burrow::fetch(resources);
#endif
#if TWIN_CLAMPY
    wii_clamp::fetch(resources);
#endif
#if TWIN_CLOUD_BLOCKS
    wii_cloud::fetch(resources);
#endif
    ResourceMgr::loadCourseMergedModelResources();
#if TWIN_WATER_BALLS
    wii_bubbles::fetch(resources);
#endif
}
