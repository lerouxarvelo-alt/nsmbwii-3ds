#pragma once

// The tower uses a flat room like the original. Gold's castle version
// patrols the pillars instead and waits for its own exit marker.
namespace larry_shell {

constexpr float speed=2.5f, acceleration=.1f, extent=104.f;
constexpr unsigned wait=200;

#if TWIN_LARRY_BLOCKS
// 01-Castle's shell selects a direction once, then lets the engine
// reflect both the speed and its target on an actual wall contact.
constexpr float castleSpeed=1.6f, castleAcceleration=.3f;
constexpr unsigned castleWait=300;
static float castleTarget(float x,float playerX,bool havePlayer,bool left,
                          float previous,unsigned elapsed) {
    if(elapsed && previous!=0.f)left=previous<0.f;
    else if(havePlayer)left=x>=playerX;
    return left ? -castleSpeed : castleSpeed;
}

// OBJ_LARRY's five centers are 72 units apart. The shipped setting at
// boss REL 0x5a27c enables a direct exit with zero lead, checked after
// movement against an inclusive window the size of one horizontal tick.
static bool castleStop(float x,float vx,unsigned elapsed) {
    if(elapsed<castleWait-1 || vx==0.f)return false;
    const float delta=vx<0.f?-vx:vx;
    const float after=x+vx;
    for(unsigned i=0;i<5;++i) {
        const float center=528.f+72.f*i;
        if(center>=after-delta && center<=after+delta)return true;
    }
    return false;
}
#endif

struct Slide {
    float vx, target;
    bool finish;
};

// Wii computes the turn point by subtracting the decelerating speeds
// from the edge until the first negative step. The 26 float subtractions
// leave 74.1 from the center, including the last negative 0.1 step.
constexpr float braking=74.1f;

static Slide next(float offset,float vx,float target,bool left,unsigned elapsed) {
    if(!elapsed) {
        if((left && offset<=-extent) || (!left && offset>=extent))left=!left;
        vx=0.f;
        target=left ? -speed : speed;
    } else if((target>0.f && offset>=braking) || (target<0.f && offset<=-braking)) {
        target=-target;
    }
    // A reversal can finish after the timer. The original checks the
    // timer in the running state and transitions one update later.
    const bool turning=(target<0.f && vx>=0.f) || (target>0.f && vx<=0.f);
    const bool last=elapsed>=wait && !turning;
    return {vx,target,last};
}

#ifndef HOST_LARRY_SHELL

// The sign of the running target is stored in the actor itself. The
// shell state's start routine resets +0x248c for each stomp.
mw_bl(0x003b8b68)
void slide(ActorBase* a) {
    auto advance=reinterpret_cast<void(*)(ActorBase*)>(0x00430bb8);
#if TWIN_LARRY_BLOCKS
    if(campaign::levelKey()==0x118u && a && a->profileId==ProfileId::Larry &&
       *reinterpret_cast<const u32*>(a)==0x005c4078u) {
        auto* here=StageInfo::instance();
        if(here && here->area==1) {
            auto& elapsed=campaign::at<u32>(a,0x248c);
            auto* mgr=PlayerMgr::instance();
            auto* p=!elapsed && mgr ? mgr->getPlayer(0) : nullptr;
            a->targetSpeedX=castleTarget(a->position.x,p?p->position.x:0.f,p!=nullptr,
                                        a->direction==Direction::cLeft,a->targetSpeedX,elapsed);
            if(!elapsed)a->speed.x=0.f;
            a->accelerationX=castleAcceleration;
            advance(a);
            const bool stop=castleStop(a->position.x,a->speed.x,elapsed);
            // Let Gold perform movement, contacts and the transition.
            // The native marker at +0x20f8 must lie on this tick's path
            // only when the Wii controller has selected a plinth.
            campaign::at<float>(a,0x20f8)=stop?a->position.x+.5f*a->speed.x:0.f;
            if(stop)elapsed=601;
            return;
        }
    }
#endif
    auto* stage=campaign::levelKey()==0x116u ? StageInfo::instance() : nullptr;
    if(!stage || stage->area!=1 || !a || a->profileId!=ProfileId::Larry ||
       *reinterpret_cast<const u32*>(a)!=0x005c4078u) {
        advance(a);
        return;
    }
    auto& elapsed=campaign::at<u32>(a,0x248c);
    // This room is locked to the center of its fighting area at x672.
    const Slide motion=next(a->position.x-672.f,a->speed.x,a->targetSpeedX,
                            a->direction==Direction::cLeft,elapsed);
    a->speed.x=motion.vx;
    a->targetSpeedX=motion.target;
    a->accelerationX=acceleration;
    advance(a);
    if(motion.finish) {
        // Gold's native shell-out transition follows crossing a patrol
        // marker plus a castle-only delay test. Point at the next half
        // step and let Gold update the collision and leave the state.
        campaign::at<float>(a,0x20f8)=a->position.x+a->speed.x*.5f;
        elapsed=601;
    }
}
#endif

}
