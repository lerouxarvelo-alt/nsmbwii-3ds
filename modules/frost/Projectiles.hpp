#pragma once
// Gold has separate input checks for starting a throw, chaining another
// before the first animation ends and special movement such as swimming.
mw_bl(0x00268BCC)
mw_bl(0x0049E160)
mw_bl(0x0026C3B4)
bool iceCheckShoot(PlayerKey* keys) {
    if(session && controls==keys) {
#if TWIN_MOUNT
        if(scripted || riding::mount.mounted() || !moves.freeShot())return false;
#else
        if(scripted || !moves.freeShot())return false;
#endif
        if(powered && !sim.canWindUp(shootReady))return false;
    }
    const bool pressed=keys->isPressedShoot();
    if(pressed && session && controls==keys && powered)playback.repeat();
    return pressed;
}

// The original fire cue is dispatched before the projectile spawn.
// Ice instead plays its cast sound once, on a successful shot.
mw_bl(0x002675FC)
void iceFireSound(PlayerObject* player,u32 id,u32 stop) {
    if(session && form!=outfit::Plain && controls==&player->key)return;
    player->playSfx(id,stop);
}

// Keep the native upper-body fire animation and its timing. At hand
// release, replace only this player's fireball in the dedicated spawn call.
mw_bl(0x0026773C)
ActorBase* iceProjectile(CourseActorMgr* mgr,ActorBase::CreateInfo* info) {
    if(session && form!=outfit::Plain && info && info->profileId==ProfileId::FireBallPlayer) {
        shootReady=powered;
        releaseX=info->position.x;releaseY=info->position.y;
        releaseDir=(info->spriteData1&0x10)?-1:1;
        return nullptr;
    }
    if(nativeVolley && info && info->profileId==ProfileId::FireBallPlayer) {
        info->spriteData1=(info->spriteData1&~0xf0u)|(nativeVolley<0?0x10:0);
        info->rotationY=reinterpret_cast<int(*)(int)>(0x003ed088)(nativeVolley<0);
        info->position.x=marker.x+nativeVolley*9;
        info->position.y=marker.y+marker.h*.55f;
    }
    return mgr->create(info);
}

// The added picture panes belong to the local 1P layout. Nothing is cached
// beyond the frame. A different archive can safely omit both pictures.
