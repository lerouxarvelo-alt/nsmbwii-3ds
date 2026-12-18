#pragma once

// USA Gold, 01-Tower. The charged actor, collision masks, particles,
// player damage and deletion are all Gold's own LarryMagic. No ownership
// of actor pointers or global timing survives a state or area change.
namespace larry_shots {

constexpr unsigned courseKey=0x116;
constexpr unsigned fireFrame=10;
constexpr float normalSpeed=1.3333330154418945f;
constexpr int aimTicks=60;

static bool course(unsigned key) {
#if TWIN_LARRY_BLOCKS
    if(key==0x118)return true;
#endif
    return key==courseKey;
}
static bool arena(unsigned key,unsigned area) {
    return course(key) && area==1;
}

static bool lastPhase(unsigned health,unsigned step) {
    return health>0 && health<=step;
}

// dEnTorideKokoopa::AttackSearch uses truncation toward zero except
// on the last orb, whose half-duration is independent of the rate.
static int duration(float rate,bool last,unsigned remaining) {
    if(last && remaining==1)return aimTicks/2;
    return rate>0.f ? int(float(aimTicks)/rate) : aimTicks;
}

// Wii writes a u16 turn, clamped within 0x3000 of the facing direction.
// The wrapped lower arc of a left-facing shot includes 0xffff.
static unsigned aim(unsigned turn,bool left) {
    turn&=65535;
    if(left) {
        if(turn<0x5000u)return 0x5000u;
        if(turn>0xb000u)return 0xb000u;
    } else {
        if(turn>0x3000u && turn<=0x8000u)return 0x3000u;
        if(turn>0x8000u && turn<0xd000u)return 0xd000u;
    }
    return turn;
}
static bool reflected(float beforeX,float beforeY,float afterX,float afterY) {
    return beforeX*afterX<0.f || beforeY*afterY<0.f;
}

#ifndef HOST_LARRY_SHOTS

static bool enabled() {
    if(!course(campaign::levelKey()))return false;
    auto* stage=StageInfo::instance();
    return stage && arena(campaign::levelKey(),stage->area);
}

static bool boss(const ActorBase* a) {
    return a && a->profileId==ProfileId::Larry &&
           *reinterpret_cast<const u32*>(a)==0x005c4078u;
}

static bool projectile(const ActorBase* a) {
    return a && a->profileId==ProfileId::LarryMagic &&
           *reinterpret_cast<const u32*>(a)==0x005a1a1cu;
}

static bool finalHealth(ActorBase* a) {
    return lastPhase(campaign::at<u32>(a,0x1060),campaign::at<u32>(a,0x1064));
}

// The damage callback at 0x800a9f1c selects Larry's 1.2x clip rate
// when his remaining HP enters the last third. The Gold attack controller
// reads the equivalent field during initialization of each new clip.
static void tick() {
    if(!enabled())return;
    auto* actors=CourseActorMgr::instance();
    auto* a=actors ? actors->searchByProfileId(ProfileId::Larry) : nullptr;
    if(boss(a) && finalHealth(a))campaign::at<float>(a,0x2104)=1.2f;
}

static void* animation(ActorBase* a) {
    // Same motion controller as 0x49c0c8 (throw_st_wait) and
    // 0x3b84a4 (throw_ed). Do not read unrelated model slots.
    auto* model=campaign::at<void*>(a,0x1074);
    if(!model)return nullptr;
    auto** controllers=campaign::at<void**>(model,32);
    return controllers ? controllers[0] : nullptr;
}

// Only state 0 of Larry::AttackSearch reaches this branch. The normal
// check uses frame 0 of a looping track (20 ticks until the wrap), then
// derives charge time from that track length. Keep the original factory
// and attachment but use the Wii thresholds in place of both values.
mw_bl(0x003b927c)
int startCharge(ActorBase* a) {
    using Native=int(*)(ActorBase*);
    auto native=reinterpret_cast<Native>(0x0049c088);
    if(!enabled() || !boss(a))return native(a);
    auto* clip=animation(a);
    if(!clip)return native(a);
    using Reached=bool(*)(void*,float);
    if(!reinterpret_cast<Reached>(0x004955ac)(clip,float(fireFrame)))return 0;

    // Gold stores the owner and allocates LarryMagic at the wand. Returning
    // false after setting step 1 skips its second copy of the same setup.
    using Create=u32(*)(ActorBase*);
    campaign::at<u32>(a,0x1f08)=reinterpret_cast<Create>(0x003b73a8)(a);
    campaign::at<int>(a,0x1f00)=duration(campaign::at<float>(a,0x2104),
        finalHealth(a),campaign::at<unsigned>(a,0x1f38));
    campaign::at<u32>(a,0x1070)=1;
    return 0;
}

// Gold checks 10.15f here, one tick late at normal speed.
mw_bl(0x003b850c)
int releaseFrame(ActorBase* a) {
    if(enabled() && boss(a)) {
        auto* clip=animation(a);
        if(clip)return reinterpret_cast<bool(*)(void*,float)>(0x004955ac)(clip,float(fireFrame));
    }
    return reinterpret_cast<int(*)(ActorBase*)>(0x0049bfc0)(a);
}

// The original virtual call at 0x3b8540 wrote the default diagonal.
// Sample the player's current center only here, as the wand lets go.
// Facing is determined by the sign of the native launch velocity.
mw_b(0x003b7064)
void release(ActorBase* a) {
    if(enabled() && projectile(a)) {
        auto* mgr=PlayerMgr::instance();
        auto* p=mgr ? mgr->getPlayer(0) : nullptr;
        if(p) {
            const float x=p->position.x+p->centerOffset.x-a->position.x;
            const float y=p->position.y+p->centerOffset.y-a->position.y;
            using Atan=s32(*)(float,float);
            using SinCos=void(*)(float*,float*,s32);
            const u32 turn=u32(reinterpret_cast<Atan>(0x0045fd9c)(y,x))>>16;
            const u32 bounded=aim(turn,a->speed.x<0.f);
            float sine,cosine;
            reinterpret_cast<SinCos>(0x0011de48)(&sine,&cosine,s32(bounded<<16));
            a->speed.x=cosine*normalSpeed;
            a->speed.y=sine*normalSpeed;
        }
    }
    reinterpret_cast<void(*)(ActorBase*)>(0x001e6580)(a);
}

// Use the native solver. Its own background tests exclude passable tiles
// and set the impact position, so there is no second tile query. A change
// in velocity sign marks the frame Gold would start the reflection.
mw_bl(0x001e6660)
void move(void* manager) {
    auto run=reinterpret_cast<void(*)(void*)>(0x001387b0);
    auto* a=reinterpret_cast<ActorBase*>(static_cast<u8*>(manager)-0xfd8);
    if(!enabled() || !projectile(a)) {
        run(manager);
        return;
    }
    const float vx=a->speed.x,vy=a->speed.y;
    run(manager);
    if(reflected(vx,vy,a->speed.x,a->speed.y)) {
        // Native LarryMagic disappearance, including collider removal.
        reinterpret_cast<void(*)(ActorBase*)>(0x001e6504)(a);
    }
}

// Gold sets up one or two shots at AttackReady (0x2305e4), but Larry's
// own throw_ed handler goes straight to recovery after every release.
// Honor the pending second orb for the final damage phase only.
mw_bl(0x003b84b4)
int finish(void* clip) {
    const int done=reinterpret_cast<int(*)(void*)>(0x00495728)(clip);
    if(!done || !enabled())return done;
    auto* actors=CourseActorMgr::instance();
    auto* a=actors ? actors->searchByProfileId(ProfileId::Larry) : nullptr;
    if(!boss(a) || !finalHealth(a) || animation(a)!=clip)return done;
    auto* larry=static_cast<ActorMultiState*>(a);
    auto& remaining=campaign::at<int>(a,0x1f38);
    if(remaining<1 || remaining>2)return done;
    --remaining;
    const u32 next=remaining ? 0x00605868u : 0x006058d4u;
    larry->changeState(*reinterpret_cast<const StateID*>(next));
    if(!remaining)campaign::at<u16>(a,0x104c)=20;
    return 0;
}
#endif

}
