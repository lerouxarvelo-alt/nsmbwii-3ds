#pragma once

// Wii 01-22 only. Gold keeps its normal boss demo, player controls,
// time award, course clear and save. A live key is never synthesized.
namespace larry_retreat {

enum Clip : unsigned {
    Inactive, Fall, Down, Wake, Crouch, Escape, Damage, Flatten
};
enum Cue : unsigned {
    Silent, FirstImpact, SecondImpact, LastImpact, WakeUp, Land, Jump
};

// USA Gold's stomp, fire and shell victory entries occupy separate
// slots in the defeat table. The castle knockback state can also
// follow an immediate finish during the state dispatch.
static Clip opening(unsigned state) {
    switch(state) {
    case 0x00605a3c:return Flatten;
    case 0x00605a60:
    case 0x00605a84:
    case 0x00605aa8:return Damage;
    default:return Inactive;
    }
}

struct Arc {
    float speedX, speedY, gravity;
};

constexpr float center=672.f, floorY=-496.f;
constexpr unsigned collapse=30, stretch=4, downLength=61, pause=40;
constexpr unsigned wakeLength=126, exitDelay=200;
// The tower actor's facing getter reads the 0x2800 turn from the Wii
// model table. Its crouch update chases that turn by 0x800 each tick.
constexpr int facing=0x2800, turnRate=0x800;

// Larry's constructor stores +126 and -126 around the arena center.
// The third gravity constant in the original float table is -0.187.
static Arc jump(float x) {
    float distance=center+126.f-x;
    if(distance<0.f)distance=-distance;
    if(distance<63.f)return {3.5f,6.75f,-.1875f};
    if(distance<126.f)return {3.75f,7.f,-.1875f};
    if(distance<189.f)return {4.25f,7.25f,-.187f};
    return {5.f,7.5f,-.1875f};
}

// Keep the countdown moving through the final 59 ticks of Gold's timer.
// Frame 60 initializes player state and must never be processed twice.
static int waitBeforeExit(unsigned elapsed,int ticks) {
    if(elapsed<=exitDelay-59 && ticks==58)return 59;
    return ticks;
}

struct Retreat {
    unsigned actor, timer, afterBonus;
    Clip clip;
    float x, y, scaleX, scaleY, frame;
    Arc motion;
    bool left;
    int yaw;

    int rotationY() const { return yaw*65536; }

    void begin(unsigned id,float startX,float startY,bool faceLeft,bool stomp) {
        actor=id;
        timer=afterBonus=0;
        x=startX;
        y=startY;
        left=faceLeft;
        yaw=left ? -facing : facing;
        frame=0.f;
        if(stomp) {
            clip=Flatten;
            scaleX=1.4f;
            scaleY=.7f;
            motion={};
        } else {
            launch();
        }
    }

    void launch() {
        clip=Damage;
        timer=0;
        scaleX=scaleY=1.2f;
        frame=0.f;
        motion={0.f,6.f,-.1875f};
    }

    Cue step(bool bonusPaid) {
        ++timer;
        if(afterBonus)++afterBonus;
        switch(clip) {
        case Flatten:
            frame=float(timer%12);
            if(timer>collapse) {
                const float blend=float(timer-collapse)/float(stretch);
                scaleX=1.4f-.2f*blend;
                scaleY=.7f+.5f*blend;
                if(timer>=collapse+stretch)launch();
            }
            break;
        case Damage:
        case Fall:
            motion.speedY+=motion.gravity;
            if(motion.speedY< -4.f)motion.speedY=-4.f;
            y+=motion.speedY;
            if(clip==Damage && motion.speedY<=2.5f) {
                clip=Fall;
                timer=0;
            }
            frame=clip==Damage ? float(timer%16) : float(timer<35 ? timer : 35);
            if(clip==Fall && y<=floorY) {
                y=floorY;
                frame=0.f;
                timer=0;
                motion={};
                clip=Down;
                return FirstImpact;
            }
            break;
        case Down:
            frame=float(timer<downLength ? timer : downLength);
            if(timer==30)return SecondImpact;
            if(timer==48)return LastImpact;
            if(bonusPaid && timer>=downLength+pause) {
                timer=0;
                frame=0.f;
                afterBonus=1;
                clip=Wake;
            }
            break;
        case Wake:
            frame=float(timer);
            if(timer==37)return WakeUp;
            if(timer==118)return Land;
            if(timer>=wakeLength) {
                timer=0;
                frame=0.f;
                left=false;
                clip=Crouch;
            }
            break;
        case Crouch:
            if(yaw<facing) {
                yaw+=turnRate;
                if(yaw>facing)yaw=facing;
            }
            frame=float(timer)*1.2f;
            if(frame>=15.f && yaw==facing) {
                timer=0;
                frame=0.f;
                motion=jump(x);
                clip=Escape;
                return Jump;
            }
            break;
        case Escape:
            if(x<center+224.f+32.f) {
                motion.speedY+=motion.gravity;
                if(motion.speedY< -4.f)motion.speedY=-4.f;
                x+=motion.speedX;
                y+=motion.speedY;
                frame=float(timer<80 ? timer : 80);
            }
            break;
        default:
            break;
        }
        return Silent;
    }
};

#ifndef HOST_LARRY_RETREAT
static Retreat active;

static bool match(ActorBase* a) {
    auto* stage=campaign::levelKey()==0x116u ? StageInfo::instance() : nullptr;
    return stage && stage->area==1 && a && a->profileId==ProfileId::Larry &&
        *reinterpret_cast<const u32*>(a)==0x005c4078u;
}

// Gold's castle routine can center the body and stop it at the wall
// after movement. Reapply the same transform before its matrix is built.
// Only execute advances the trajectory or plays sound.
static void transform(ActorBase* a) {
    a->position.x=active.x;
    a->position.y=active.y;
    a->rotation.x=a->rotation.z=0;
    a->rotation.y=active.rotationY();
    a->scale.x=a->scale.z=active.scaleX;
    a->scale.y=active.scaleY;
    a->direction=active.left ? Direction::cLeft : Direction::cRight;
}
static bool pose(ActorBase* a,unsigned* clip,float* frame) {
    if(!clip || !frame || !active.clip || !match(a) ||
       active.actor!=a->getId().getValue() || campaign::at<u32>(a,0x1060))return false;
    transform(a);
    *clip=unsigned(active.clip);
    *frame=active.frame;
    return true;
}

static void sound(Cue event,ActorBase* a) {
#if TWIN_AMBIENT && defined(WII_LARRY_SOUNDS)
    static const u32 sounds[]={0,wii_ambient::LarryDown,wii_ambient::LarryBounce,
        wii_ambient::LarrySettle,wii_ambient::LarryWake,
        wii_ambient::LarryLand,wii_ambient::LarryEscape};
    if(event!=Silent)playSfx(sounds[event],a->position,false);
#else
    (void)event;
    (void)a;
#endif
}

// The controller already has the player demo, 260-tick celebration,
// live time-to-score conversion and final save. Hand the win straight
// to the controller in the same update as the defeat landing.
static void award(ActorBase* demo) {
    // Together these skip the key-spawn branch at 0x230efc and provide
    // the single-player slot and completion flag read at 0x230edc.
    campaign::at<int>(demo,0x1018)=0;
    campaign::at<u8>(demo,0x1049)=1;
    campaign::at<u8>(demo,0x1053)=1;
    campaign::at<u8>(demo,0xffb)=1;
}

// The entrance adapter owns the single per-Larry execute call.
static int execute(ActorBase* a) {
    auto native=reinterpret_cast<int(*)(ActorBase*)>(0x0022fe68);
    if(!match(a) || campaign::at<u32>(a,0x1060)) {
        active.clip=Inactive;
        return native(a);
    }
    const auto state=u32(static_cast<ActorMultiState*>(a)->getCurrentStateID());
    const Clip start=opening(state);
    const bool stomp=start==Flatten;
    if(start==Inactive) {
        active.clip=Inactive;
        return native(a);
    }
    auto* mgr=CourseActorMgr::instance();
    auto* demo=mgr ? mgr->searchByProfileId(ProfileId::KokoopaDemo) : nullptr;
    if(!demo || demo->profileId!=ProfileId::KokoopaDemo ||
       *reinterpret_cast<const u32*>(demo)!=0x005a68dcu) {
        active.clip=Inactive;
        return native(a);
    }
    auto& tick=campaign::at<int>(demo,0x102c);
    const auto step=campaign::at<u8>(demo,0xffe);
    Cue event=Silent;
    if(!active.clip || active.actor!=a->getId().getValue()) {
        auto* players=PlayerMgr::instance();
        auto* player=players ? players->getPlayer(0) : nullptr;
        const bool left=player ? player->position.x<a->position.x : a->direction==Direction::cLeft;
        active.begin(a->getId().getValue(),a->position.x,a->position.y,left,stomp);
    } else {
        event=active.step(step==4 && tick==59);
        if(event==FirstImpact)award(demo);
        // Start Gold's celebration exactly when the down clip and its
        // 40-tick hold finish. Step 2 also waits for players to land.
        if(step==2 && active.clip==Down && tick==75 &&
           active.timer>0 && active.timer<downLength+pause)
            tick=int(downLength+pause-active.timer);
        if(step==4 && active.afterBonus)
            tick=waitBeforeExit(active.afterBonus,tick);
    }

    // Gold normally sets BattleDone at the beginning of its knockout
    // jump (0x22d960). That lets the controller stop the course clock
    // and initialize its handoff *before* the landing flags above.
    if(active.clip==Damage && active.timer==0)
        campaign::at<u8>(demo,0xffa)=1;

    // The terminal substeps suppress castle knockback and the bottom-
    // of-camera key trigger. Keep Gold's animation and matrix update.
    campaign::at<u32>(a,0x1070)=stomp ? 2u : 3u;
    a->speed.x=a->speed.y=a->speed.z=0.f;
    a->accelerationY=0.f;
    transform(a);
    sound(event,a);
    return native(a);
}
#endif

}
