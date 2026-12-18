#pragma once
#define WII_RIDER_ENABLED 1
#include "WiiRider.hpp"
#include "WiiRiderGoal.hpp"
#include "WiiRiderSounds.hpp"
#include "WiiRiderModel.hpp"
#include "WiiFruitGame.hpp"
#include "enemy/Enemy.h"

namespace { using RideCollisionSet=Shell; }
namespace riding {
static Rider mount;
static Goal goal;
static Model model;
static Orchard orchard;
static unsigned pending,transfer;
static bool damage,drawCargo;
static frostpose::Pose parts;
static RideCollisionSet guard;
// Shell in the powerup runtime is the collider guard above. Link only
// Gold's native slide state here to keep the two types distinct.
extern const StateID shellSlide __asm__("_ZN5Shell18StateID_ShellSlideE");

static Food edible(unsigned profile,ice::Kind kind) {
    using namespace ProfileId;
    switch(profile) {
        case Nokonoko:case Met:case Togezo:case ReverseTogezo:case TogeMet:
        case Patapata:case Bomhei:case ParaBomhei:case Killer:case SearchKiller:
        case FireBallBros:case FireBallPakkun:case FireBallKeronpa:
            return Food::Hold;
        case Karon:case PatapataRot:case PukupukuRot:case PukupukuBig:
        case KokoopaMagic:case LarryMagic:case BuiBuiFire:case KoopaFire:
        case NetNokonokoLR:case NetNokonokoUD:case JugemBody:
            return Food::None;
        default:break;
    }
    using ice::Kind;
    return (kind==Kind::Walk || kind==Kind::Fly || kind==Kind::Swim ||
            kind==Kind::Rooted)?Food::Swallow:Food::None;
}
struct World {
    bool wall(float x,float y)const{return game.tile(x,y)==ice::Tile::Solid;}
    bool floor(float x,float bottom,float y)const {
        const float mid=y-.01f;
        for(int i=-1;i<=1;++i){
            auto t=game.tile(x+5*i,bottom);
            if(t==ice::Tile::Solid || t==ice::Tile::Slab ||
                (t==ice::Tile::Platform && (unsigned(-bottom)&15)<4 && mid>=bottom))
                return true;
        }
        return false;
    }
    bool lost(float x,float y,float py)const{
        return y<py-340 || game.hostileLiquid({x,y,6,20}) || x<0 || x>=65535;
    }
    bool alive(int id)const {
#if TWIN_POKEY
        if(id==wii_pokey::Meal::token)return wii_pokey::meal.alive(id);
#endif
        if(FruitBook::tagged(id))return orchard.book.alive(id);
        return ready(actor(id));
    }
    void play(Cue cue,float x,float y)const {
        // The flutter is a held loop. It is started by tick() only on
        // frames that actually lift the player and stops on release.
        static const unsigned events[]={
            sound::Pop,sound::Hatch,sound::Board,0,0,sound::Tongue,0,sound::Gulp,
            sound::Spit,sound::Hit,sound::Catch,sound::Wall,sound::GroundOff};
        static_assert(sizeof(events)/sizeof(*events)==unsigned(Cue::Count),"rider cue table");
        unsigned id=events[unsigned(cue)];
        if(cue==Cue::Off)
            id=(activeRig && activeRig->isLuigi?sound::Luigi0:sound::Mario0)+frame%3;
        if(cue==Cue::Gulp && mount.hold)id=sound::Eat;
        if(id)playSfx(id,Vec3f(x,y,game.z),false);
        if(cue==Cue::Hatch || cue==Cue::Board || cue==Cue::Hit)
            spawnEffect(BR_Mr_LandSmokeStar_2,Vec3f(x,y+3,game.z));
#ifdef TWIN_DEBUG
        campaign::trace("mount",unsigned(cue),unsigned(x),unsigned(-y),unsigned(mount.state));
#endif
    }
    Food take(const ice::Box& sensor,ice::Target& out)const {
#if TWIN_POKEY
        if(wii_pokey::take(sensor,out))return Food::Swallow;
#endif
        if(orchard.probe(sensor,out))return Food::Fruit;
        if(!game.target(sensor,out) || out.body.r>20 || out.body.h>48)return Food::None;
        auto* a=actor(out.id);
        if(!ready(a))return Food::None;
#if TWIN_POKEY
        if(wii_pokey::relevant(a))return Food::None;
#endif
        Food food=edible(a->profileId,out.kind);
        if(food==Food::None)return food;
        // Drop all active colliders from this same actor. It stays alive
        // for its native visual until swallowed or the projectile expires.
        auto* mgr=ActorCollisionCheckMgr::instance();
        if(!mgr)return Food::None;
        if(!guard.suspend(a))return Food::None;
        a->doExecute=false;
        parts.clear();
        return food;
    }
    bool releaseShell(const ice::Target& t,const ShellLaunch& launch)const {
        auto* a=actor(t.id);
        if(!ready(a))return false;
        // Use only profiles whose Gold type derives from Shell.
        switch(a->profileId) {
        case ProfileId::Nokonoko:case ProfileId::Patapata:
        case ProfileId::Met:case ProfileId::Togezo:
        case ProfileId::ReverseTogezo:case ProfileId::TogeMet:break;
        default:return false;
        }
        auto* shell=static_cast<Enemy*>(a);
        float x=launch.x,y=launch.y;
        // Wii snaps the bottom out of a solid tile or retracts the
        // release to the rider when the mouth is against a wall.
        if(wall(x,y) && !wall(x,y+16.f))y=-16.f*int(-y/16.f);
        if(wall(x,y+8.f))x=mount.x;
        shell->position=shell->lastPosition=Vec3f(x,y,game.z);
        shell->direction=launch.dir>0?Direction::cRight:Direction::cLeft;
        shell->playerNum=0;
        shell->speed=Vec3f(launch.vx,launch.vy,0);
        shell->visible=shell->doExecute=true;
        shell->changeState(shellSlide);
        shell->accelerationY=launch.gravity;
        shell->noHitPlayer.mTimer[0]=launch.grace;
        guard.resume(shell);
        parts.clear();
#ifdef TWIN_DEBUG
        campaign::trace("spit-shell",shell->profileId,unsigned(x),unsigned(-y),unsigned(shell->speed.x*100));
#endif
        return true;
    }
    void remove(const ice::Target& t,bool eaten)const {
#if TWIN_POKEY
        if(t.id==wii_pokey::Meal::token) {
            auto snack=wii_pokey::meal;
            wii_pokey::meal={};
            if(!eaten)return;
            if(snack.fruit)orchard.pokey(snack.pieces,mount);
            else if(auto* scores=ScoreMgr::instance())
                scores->addScore(Vec3f(mount.x,mount.y+18,game.z),ScoreMgr::RewardType::cPoints200,0,true);
            return;
        }
#endif
        if(FruitBook::tagged(t.id)) {
            if(eaten)orchard.accept(t.id,mount);
            return;
        }
        auto* a=actor(t.id);
        if(!ready(a))return;
        if(eaten) {
            Vec3f at(mount.x+10*mount.dir,mount.y+20,game.z);
            if(auto* score=ScoreMgr::instance())score->addScore(at,ScoreMgr::RewardType::cPoints200,0,true);
        }
        a->requestDelete();
    }
    bool strike(const ice::Box& box,int original)const {
        ice::Target t;
        if(!game.target(box,t) || t.id==original)return false;
        auto* hit=actor(t.id);
        if(!ready(hit))return false;
        if(edible(hit->profileId,t.kind)!=Food::None) {
            hit->removeCollisionCheck();
            // Non-shell projectiles are not ice powers. A hit awards
            // points without spawning a frozen block or bonus coin.
            if(auto* score=ScoreMgr::instance())
                score->addScore(hit->position,ScoreMgr::RewardType::cPoints200,0,true);
            hit->requestDelete();
        }
        return true;
    }
};
static World field;

static bool stepAudio(PlayerObject* p,unsigned id) {
    if(!session || !p || &p->key!=controls || !mount.mounted() || scripted || isPaused)return false;
    if(outfit::floorStep(id)) {
        playSfx(activeRig && activeRig->isLuigi?sound::StepL:sound::Step,p->position,false);
        return true;
    }
    if(outfit::floorLand(id)) {
        p->playFootstepSound(SE_PLY_LAND_YOSHI);
        return true;
    }
    return false;
}

static bool egg(const Vec3f& pos,ItemType type) {
    if(!stockEnabled() || (type!=ItemType::cKinoko && type!=ItemType::cFlower))return false;
    unsigned key=campaign::levelKey();
    auto* stage=StageInfo::instance();
    if(!key || !stage || !block(key,stage->area,pos.x,pos.y))return false;
    if(mount.mounted() || (mount.active() && ice::absval(mount.x-pos.x)<224))return false;
    if(!model.make()) {
#ifdef TWIN_DEBUG
        campaign::trace("mount-model-missing",key,stage->area,unsigned(pos.x),unsigned(-pos.y));
#endif
        return false;
    }
    mount.dismiss(field);
    mount.hatch(pos.x,pos.y+16.f,pos.x>marker.x?-1:1);
    field.play(Cue::Pop,mount.x,mount.y);
    return true;
}

static bool controlsFor(PlayerKey* keys) {
    if(!mount.mounted())return false;
    pending|=keys->buttonsPressed;
    keys->buttonsHeld&=~PlayerKey::BUTTON_ACTION;
    keys->buttonsPressed&=~PlayerKey::BUTTON_ACTION;
    return true;
}

// Pipe demos align the actor before cInsideDokan is set, and clear
// that status several frames before the player can move again.
static bool inTransit,covered;
static float pipeStart;
static unsigned pipeDirection;
static bool pipeRiding() {
    return inTransit && !covered && mount.mounted() && !departing;
}
static bool pipePose(PlayerObject* p) {
    if(!mount.mounted() || departing)return false;
    const auto* demo=p->demoStateMgr.getStateID();
    const bool vertical=demo==&PlayerBase::StateID_DemoInDokanU ||
        demo==&PlayerBase::StateID_DemoInDokanD ||
        demo==&PlayerBase::StateID_DemoOutDokanU ||
        demo==&PlayerBase::StateID_DemoOutDokanD;
    const bool side=demo==&PlayerBase::StateID_DemoInDokanR ||
        demo==&PlayerBase::StateID_DemoInDokanL ||
        demo==&PlayerBase::StateID_DemoOutDokanR ||
        demo==&PlayerBase::StateID_DemoOutDokanL;
    if(!inPipe && !inTransit && !vertical && !side &&
       demo!=&PlayerBase::StateID_DemoNextGotoBlock)return false;
    if(vertical || side)model.vertical=vertical;
    // A mounted Propeller cap reaches just past the normal actor bounds.
    // Keep it behind the rim until the exit starts moving, and after the
    // native forty-pixel descent is complete.
    const unsigned turn=demo==&PlayerBase::StateID_DemoInDokanD?1u:
                        demo==&PlayerBase::StateID_DemoOutDokanD?2u:0u;
    if(!inTransit || turn!=pipeDirection)pipeStart=p->position.y;
    pipeDirection=turn;
    covered=(turn==1 && p->position.y<=pipeStart-39.f) ||
            (turn==2 && p->position.y<=pipeStart);
    inTransit=true;
    // Only the course key survives an actual unload. The usual room
    // change keeps the same live player and mount throughout the demo.
    transfer=campaign::levelKey();
    marker.x=mount.x=p->position.x;
    marker.y=mount.y=p->position.y;
    game.z=p->position.z;
    mount.dir=p->direction==Direction::cLeft?-1:1;
    mount.animate(Rwait,float(mount.cycle++%140));
    pending=0;
    return true;
}

static void tick(PlayerObject* p,ice::Player& input,const outfit::Contact& c) {
    if(transfer) {
        auto* stage=StageInfo::instance();
        if(!mount.mounted() && transfer==campaign::levelKey() && stage &&
           stage->entranceType==StageInfo::EntranceType::MID_LEVEL_WARP && model.make())
            mount.board(input.body.x,input.body.y,input.facing);
        transfer=0;
    }
    inTransit=model.vertical=false;
    if(!mount.active() && !orchard.step){pending=0;damage=false;return;}
    if(!eligible(campaign::levelKey())){mount.dismiss(field);return;}
    unsigned held=p->key.buttonsHeld;
    int hip=p->isStatus(PlayerStatus::cHipAttackFall)?2:p->isStatus(PlayerStatus::cHipAttackLand)?3:
            p->isStatus(PlayerStatus::cHipAttackStandUp)?1:0;
    Input in{input.body.x,input.body.y,input.vx,input.vy,input.facing,
             c.floor,c.head,bool(held&PlayerKey::BUTTON_JUMP),bool(held&PlayerKey::BUTTON_DOWN),
             bool(pending&PlayerKey::BUTTON_RUN),bool(pending&PlayerKey::BUTTON_ACTION),
             c.blocked,c.swim,p->powerup==Powerup::cMega,damage,hip};
    pending=0;damage=false;
    auto out=mount.advance(field,in);
    orchard.tick(p,mount);
    if(out.snap) {
        p->position.x=input.body.x=out.x;
        p->position.y=input.body.y=out.y;
        p->speed.y=input.vy=0;
    }
    if(out.off && out.dy>0) {
        if(c.floor && in.off && !in.damage)p->speedX=p->speed.x=-in.face;
        p->setJump(out.dy,p->speedX,true,1,1,false);
        p->speed.y=input.vy=out.dy;
    }
    if(out.boost) {
        // Native Gold applies its own fall acceleration after this tick.
        // Keep the Wii target velocity independent of that integrator.
        p->speed.y=out.dy-ice::clamp(p->accelerationY,-.34f,0.f);
        input.vy=out.dy;
        const float vx=p->speedX;
        if(ice::absval(vx)>1.5f) {
            float cap=ice::maxf(1.5f,ice::absval(vx)-.05f);
            const bool same=vx>0 ? (held&PlayerKey::BUTTON_RIGHT) : (held&PlayerKey::BUTTON_LEFT);
            if(same)cap-=ice::minf(.05f,ice::absval(p->accelerationX));
            p->speedX=p->speed.x=input.vx=vx>0 ? cap : -cap;
        }
        playSfxWhileCalled(sound::Flutter,p->getId(),p->position);
    }
    if(mount.mounted()) {
        input.shoot=input.canGrab=false;
        shootReady=false;
    }
    if(mount.cargo && !FruitBook::tagged(mount.captured.id)) {
#if TWIN_POKEY
        if(mount.captured.id==wii_pokey::Meal::token)return;
#endif
        auto* a=actor(mount.captured.id);
        if(ready(a))a->visible=mount.visible;
    }
}
static bool presenting(){return goal.active() || pipeRiding();}
static void transition(PlayerObject* p) {
    if(!mount.active())return;
    if(goal.active() || (mount.mounted() && !inPipe && p->isStatus(PlayerStatus::cGoalPoleTouched))) {
        if(!goal.active()) {
            mount.drop(field,false);
            mount.mouth=Mouth::Idle;
            pending=0;
        }
        const auto anim=activeRig?activeRig->currAnimId:AnimId::cInvalid;
        game.z=p->position.z;
        goal.step(mount,anim,p->position.x,p->position.y,p->direction==Direction::cLeft?-1:1);
#ifdef TWIN_DEBUG
        if(goal.age==0 || (goal.age<180 && goal.age%15==0))
            campaign::trace("rider-goal",goal.elapsed,unsigned(anim),unsigned(p->position.x),unsigned(-p->position.y));
#endif
        return;
    }
    if(pipePose(p))return;
    if(inPipe || p->isStatus(PlayerStatus::cGoalPoleTouched))mount.dismiss(field);
}

static void clear() {
    inTransit=false;
    if(departing)transfer=0;
    model.clear();
    goal={};
    orchard.clear();
    mount={};damage=drawCargo=false;pending=0;
    parts.clear();
}
static bool cargo(const fBase* a) {
    return mount.cargo && mount.visible && a && !a->isDeleteRequested() &&
           a->getId().getValue()==mount.captured.id;
}
static void relocate(SkeletalModelWrapper* wrapper) {
    if(!drawCargo || !wrapper)return;
    auto* mdl=wrapper->getModel();
    if(!mdl || mdl->GetParent())return;
    auto& t=mdl->Transform();
    const auto pos=t.GetTranslate();
    for(auto& part:parts.parts) {
        if(!part.identity)part={mdl,pos.x,pos.y,pos.z};
        if(part.identity!=mdl)continue;
        t.SetTranslate(part.x+mount.offsetX,part.y+mount.offsetY,game.z+18);
        wrapper->updateTransform();
        break;
    }
}
} // namespace riding

// Replace only the indirect setDamage2 dispatch inside normal damage.
// Gold has already checked its no-damage states. The original virtual
// target arrives unchanged in r3, including for non-Wii courses.
mw_bl(0x0027C758)
bool wiiMountHit(PlayerObject* p,ActorBase* other,DamageType type,
                 bool (*normal)(PlayerObject*,ActorBase*,DamageType)) {
#if TWIN_POKEY
    if(session && riding::mount.mounted() && p && &p->key==controls && !scripted &&
       wii_pokey::bounce(p,other))return true;
#endif
    if(session && riding::mount.mounted() && p && &p->key==controls &&
       campaign::levelKey() && !scripted && !p->starTimer && !p->invulnTimer &&
       (type==DamageType::cNormal || type==DamageType::cFire || type==DamageType::cSlide)) {
        p->invulnTimer=100;
        riding::damage=true;
        return true;
    }
    return normal(p,other,type);
}
