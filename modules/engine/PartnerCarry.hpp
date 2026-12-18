#pragma once
#include "IceCore.hpp"

// Use the same skinned lift, walk, hold and throw tracks as carryable ice.
// Keep the animation independent of the actor being carried.
namespace partner {
static ice::Motion pose;
static ice::Player player(PlayerObject* p){
    ice::Player h{};
    h.body={p->position.x,p->position.y,6,p->height};
    h.facing=p->direction==Direction::cLeft?-1:1;
    h.hold=p->key.buttonsHeld&PlayerKey::BUTTON_RUN;
    h.vx=p->speedX;h.vy=p->speed.y;
    h.air=!p->isNowBgCross(BgCross::cFoot);
    h.shortForm=p->height<22.f;
    return h;
}
static void clear(){pose={};}
static void begin(PlayerObject* p,float x,float y){
    pose.begin(player(p),{x,y,7,17});
    playSfx(0x010004af,p->position,false);
}
static void advance(PlayerObject* p){
    if(!pose.active)return;
    pose.advance(player(p));
    if(pose.startThrow)playSfx(0x010004b0,p->position,false);
}
static bool position(PlayerObject* p,float& x,float& y){
    auto h=player(p);
    ice::Box b{};
    pose.position(b,h);
    x=b.x;y=b.y;
    if(pose.throwing()){
        float f=ice::minf(1,pose.wind*.2f);
        x+=f*10*pose.dir;y-=f*5;
    }
    return pose.released;
}
static bool request(PlayerKey* k){
    using K=PlayerKey;
    // Run plus the action key is the handheld equivalent of shake to lift.
    return (k->buttonsHeld&K::BUTTON_RUN)&&(k->buttonsPressed&K::BUTTON_ACTION);
}
static void mask(PlayerKey* k){
    unsigned flags=PlayerKey::BUTTON_ACTION|PlayerKey::BUTTON_DOWN;
    if(pose.locked())flags|=PlayerKey::BUTTON_LEFT|PlayerKey::BUTTON_RIGHT|PlayerKey::BUTTON_JUMP;
    k->buttonsHeld&=~flags;k->buttonsPressed&=~flags;
}
}
