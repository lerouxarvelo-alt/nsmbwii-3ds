#pragma once
static outfit::Contact contact(PlayerObject* p) {
    auto bg=[p](int f){return p->isNowBgCross(f);};
    auto st=[p](int f){return p->isStatus(f);};
    bool swim=st(PlayerStatus::cSwim);
    bool wet=bg(BgCross::cWaterTouch)||bg(BgCross::cWaterShallow)||swim;
    bool blocked=scripted || p->isInDemo || st(PlayerStatus::cInsideDokan) ||
       st(PlayerStatus::cGoalPoleTouched) || st(PlayerStatus::cDemoControl) ||
       st(PlayerStatus::cPole) || st(PlayerStatus::cTarzanRope) || st(PlayerStatus::cKaniHang) || !activeRig || p->isCarry() || sim.motion.active ||
       st(PlayerStatus::cStunned) || st(PlayerStatus::cOutOfPlay) || st(PlayerStatus::cStone) ||
       st(PlayerStatus::cStopExecute) || st(PlayerStatus::cHang) || st(PlayerStatus::cVine) ||
       st(PlayerStatus::cQuake) || p->powerup==Powerup::cMega;
    if(activeRig && outfit::locked(moves,activeRig->currAnimId,
            st(PlayerStatus::cHipAttackFall) || st(PlayerStatus::cHipAttackLand) ||
            st(PlayerStatus::cHipAttackStandUp)))blocked=true;
#if TWIN_CLOUD_BLOCKS
    if(wii_cloud::riding(p))blocked=true;
#endif
    bool surface=false;
    if(auto* map=TileMgr::instance)
        surface=map->liquidType==TileMgr::LIQUID_TYPE_WATER && p->position.y>map->liquidLevel-19.f &&
                p->position.y<map->liquidLevel+5.f;
#if TWIN_WATER_BALLS
    float localLevel;
    if(!surface && wet)surface=wii_bubbles::atSurface(p->position,localLevel);
#endif
    const bool propel=form==outfit::Propeller && !blocked;
    const bool wallJump=propel && p->stateMgr.getStateID()==&PlayerObject::StateID_WallJump;
    return {bg(BgCross::cFoot),bg(BgCross::cHead),bg(BgCross::cWallTouchL)||bg(BgCross::cWallPressL),
        bg(BgCross::cWallTouchR)||bg(BgCross::cWallPressR),bg(BgCross::cIce),wet,swim,blocked,
        p->speedX,p->speed.y,p->direction==Direction::cLeft?-1:1,surface,
        propel && st(PlayerStatus::cWallSlide),wallJump};
}

// Only the normal growth tail call, shared by mushroom and flower.
// Reuse the native timing and mixer when Gold queued a new suit.
mw_b(0x00278f48)
void* suitGrowth(void* audio,u32 id) {
    if(session && id==SE_PLY_CHANGE_BIG && pending!=outfit::Plain) {
        channel.growth=pending;
        id=pending==outfit::Ice?IceGrow:pending==outfit::Penguin?PenguinCue:PropellerCue;
    }
    return reinterpret_cast<void*(*)(void*,u32)>(0x00139b0c)(audio,id);
}

// These are the two actor paths that tolerate an unavailable sound
// handle. Player requests only. Keep the same engine path for every
// other sound and the original water-pipe routing for native forms.
static void* courseSound(void* self,u32 ownerId,u32 id,u32 arg,u32 options) {
    if(session && controls) {
        // Gold has already moved the player and camera on exit. Let the
        // native sound actor supply the destination position and handle.
        // The last free-control marker can still point to the other room.
        if(id==SE_PLY_WATER_DOKAN_IN_OUT && form!=outfit::Plain)
            id=WaterPipeCue;
        if(!scripted && channel.suppress(moves,id))return nullptr;
        if(form!=outfit::Plain) {
            if(id==SE_PLY_ROLLING)id=RollCue;
            if(id==SE_PLY_HIP_ATTACK)id=ImpactCue;
        }
    }
    return reinterpret_cast<void*(*)(void*,u32,u32,u32,u32)>(0x0048601c)(self,ownerId,id,arg,options);
}
mw_bl(0x00213964)
void* suitLoop(void* self,u32 who,u32 id,u32 arg,u32 opt) {
    return courseSound(self,who,id,arg,opt);
}
mw_bl(0x00213afc)
void* suitNote(void* self,u32 who,u32 id,u32 arg,u32 opt) {
    return courseSound(self,who,id,arg,opt);
}

static void footstep(PlayerObject* p,int id) {
#if TWIN_MOUNT
    if(riding::stepAudio(p,id))return;
#endif
    if(session && &p->key==controls && form==outfit::Penguin && !inPipe && !isPaused) {
        if(outfit::floorStep(id)) {
            if(!moves.sliding() && moves.mode!=outfit::Paddle)
                playSfx(activeRig && activeRig->isLuigi?FootLuigi:FootMario,p->position,false);
            return;
        }
        if(outfit::floorLand(id)) id=SE_PLY_LAND_PNGN;
    }
    p->playFootstepSound(id);
}
mw_b(0x001ef2f0)
void suitLanding(PlayerObject* p,int id) {footstep(p,id);}
mw_b(0x001f169c)
void suitStep(PlayerObject* p,int id) {footstep(p,id);}
mw_bl(0x0027033c)
void suitFootL(PlayerObject* p,int id) {footstep(p,id);}
mw_bl(0x00270aac)
void suitFootR(PlayerObject* p,int id) {footstep(p,id);}

// Run the normal keys first. Limit input only on the active player's
// lift, leaving the run button available for the release check.
