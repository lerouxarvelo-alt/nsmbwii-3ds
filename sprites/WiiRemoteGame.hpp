#pragma once
#include "WiiRemote.hpp"

#ifndef TWIN_REMOTE_FORWARD
#define TWIN_REMOTE_FORWARD campaign::Up
#endif
#ifndef TWIN_REMOTE_REVERSE
#define TWIN_REMOTE_REVERSE campaign::Down
#endif

#if TWIN_TILT_PLATFORMS
#include "WiiTiltGame.hpp"
#endif

namespace wii_remote {
struct Ride {
    unsigned id,timer;
    Trolley trolley;
};
static Ride rides[2];

static void clear() {
    for(auto& entry:rides)entry={};
#if TWIN_TILT_PLATFORMS
    wii_tilt::clear();
#endif
}

static void refresh(ActorBase* lift) {
    auto* data=reinterpret_cast<u8*>(lift);
    using Refresh=void(*)(void*,const Vec3f*,float);
    reinterpret_cast<Refresh>(0x0033ce8c)(data+0xfec,&lift->position,
                                       *reinterpret_cast<float*>(data+0x1280));
}

static bool update(ActorBase* lift) {
#if TWIN_TILT_PLATFORMS
    if(campaign::levelKey()==0x0704) {
        auto* pad=campaign::controller();
        if(!wii_tilt::move(lift,pad?campaign::at<unsigned>(pad,0x110):0))return false;
        refresh(lift);
        return true;
    }
#endif
    if(campaign::levelKey()!=0x0805)return false;
    auto* room=StageInfo::instance();
    auto* camera=BgScrollMgr::instance();
    if(!room || room->area || room->zone || !camera)return false;
    const unsigned path=lift->spriteData1;
    if(path!=0x2b && path!=0x3b)return false;
    auto* mgr=PlayerMgr::instance();
    auto* p=mgr?mgr->getPlayer():nullptr;
    auto* carrier=reinterpret_cast<BgCollision*>(reinterpret_cast<u8*>(lift)+0x1068);
    const bool riding=p && p->isNowBgCross(BgCross::cFoot) &&
        p->bgCollisionCheck.getCollisionOwnerFoot()==carrier;
    auto* pad=campaign::controller();
    const unsigned held=pad?campaign::at<unsigned>(pad,0x110):0;
    const bool ahead=held&TWIN_REMOTE_FORWARD,back=held&TWIN_REMOTE_REVERSE;
    auto& ride=rides[path==0x3b];
    const unsigned id=lift->getId().getValue();
    if(ride.id!=id || !ride.timer)ride={id,0,{}};
    auto& state=ride.trolley;
    if(path==0x2b)state.tick(first,camera->screenCenterX,riding,ahead,back);
    else state.tick(second,camera->screenCenterX,riding,ahead,back);
    lift->position.x=state.x;
    lift->position.y=-state.y;
    // A waiting LiftRail skips the model rebuild at 0x29b3c4.
    // Refresh the same instance once using its measured platform width.
    refresh(lift);
    ++ride.timer;
#ifdef TWIN_DEBUG
    if((ride.timer&63)==1 && p)
        campaign::trace("remote",int(state.x),int(camera->screenCenterX),int(p->position.x),
                        unsigned(-p->position.y)*16u+riding+2u*ahead+4u*back);
#endif
    return true;
}
}

// In Gold's LiftRail::onExecute the native animation and floor resolve
// immediately after this dispatch. Keep the native ride and collision
// for both 8-5 trolleys and the optional control platforms in 7-4.
mw_bl(0x0029b37c)
void wiiRailMove(void* machine) {
    auto* lift=reinterpret_cast<ActorBase*>(static_cast<u8*>(machine)-0xfd8);
    if(!wii_remote::update(lift))
        reinterpret_cast<void(*)(void*)>(0x001387b0)(machine);
}
