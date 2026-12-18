#pragma once
#include "PatrolGoomba.hpp"

namespace patrol_goomba {
// One room contains 4+8 or 2+4+8 actors including retired parents.
// Entries carry Gold IDs only. Clear with the rescue room on every exit.
static Unit units[14];
static void clear() { for(auto& u:units)u.size=0; }

static Unit* lookup(ActorMultiState* a,unsigned size) {
    Unit* slot=nullptr;
    const auto id=a->getId().getValue();
    for(auto& u:units){
        if(!u.size) {if(!slot)slot=&u;}
        else if(u.id==id)return &u;
    }
    if(slot)slot->start(id,size);
    return slot;
}

static void dimensions(ActorMultiState* a,unsigned size) {
    const Body b=body(size);
    a->scale=Vec3f(float(size),float(size),float(size));
    auto& c=a->aCollisionCheck.info;
    c.centerOffset=Vec2f(0,b.halfHeight);
    c.halfSize=Vec2f(b.radius,b.halfHeight);
    using Sensor=ActorBgCollisionCheck::Sensor;
    const Sensor foot{-b.foot,b.foot,0};
    const Sensor right{3,b.halfHeight,b.side};
    const Sensor left{3,b.halfHeight,-b.side};
    const Sensor up{0,0,float(size)*16};
    auto& checker=a->collisionCheck;
    checker.setSensor(&foot,Direction::cDown);
    checker.setSensor(&right,Direction::cRight);
    checker.setSensor(&left,Direction::cLeft);
    checker.setSensor(&up,Direction::cUp);
}

static void emit(ActorMultiState* parent,Unit& u) {
    auto* mgr=CourseActorMgr::instance();
    if(!mgr)return;
    for(unsigned n=0;n<children(u.size,u.pound);n++) {
        const auto b=child(u.size,u.pound,n);
        ActorBase::CreateInfo info{};
        info.profileId=ProfileId::Kuribo;
        // USA Gold ActorInfos[240] (Kuribo). The course manager expects the
        // full spawn packet even for children with no course sprite. A null
        // entry makes ActorBase read bounds and flags from the zero page.
        static_assert(ProfileId::Kuribo==240, "Check the Gold actor table");
        info.actorInfo=reinterpret_cast<ActorInfo*>(0x005751c8);
        info.parentId.invalidate();
        info.layer=parent->layer;
        info.position=parent->position;
        info.position.x+=b.x;
        info.position.y+=b.y;
        auto* born=static_cast<ActorMultiState*>(mgr->create(&info));
        if(!born)continue;
        if(auto* record=lookup(born,b.size)) {
            record->born(b);
            born->direction=b.vx>0?Direction::cRight:Direction::cLeft;
            born->speed.x=b.vx;
            born->speed.y=b.vy;
            born->removeCollisionCheck();
        }
    }
    spawnEffect(BR_Mr_LandSmokeStar_2,parent->position);
}

static void native(void* state) {
    reinterpret_cast<void(*)(void*)>(0x001387b0)(state);
}

static void update(ActorMultiState* a,void* state,Unit& u) {
    // Native Walk, Turn and flat-stomp state. Shell, star and ice kills
    // follow their stock death paths and never create stomp children.
    constexpr unsigned walk=0x00610754, squashed=0x0060eeec;
    const auto before=u32(a->getCurrentStateID());
    if(u.phase==Finished || rescue::gameplay.state.phase!=rescue::Phase::Gather){
        a->requestDelete();
        return;
    }
    if(u.size==1 && u.phase==Walk)return native(state);
    if(u.size>1 && u.phase!=Press && a->scale.x!=float(u.size))dimensions(a,u.size);
    ++u.frame;
    if(u.phase==Press && u.pound){
        if(u.release()){
            emit(a,u);
            a->requestDelete();
        }
        return;
    }
    const float oldY=a->speed.y;
    if(before==walk){
        if(u.phase==Walk) {
            a->speed.x=a->direction==Direction::cLeft ? -body(u.size).speed : body(u.size).speed;
        } else if(u.phase!=Press) a->speed.x=u.vx;
    }
    native(state);
    const auto current=u32(a->getCurrentStateID());
    if(u.size>1 && current==squashed && campaign::at<u8>(a,0x1099)){
        u.press(false);
        if(u.release()){
            emit(a,u);
            a->requestDelete();
        }
        return;
    }
    if(current!=walk || u.phase==Walk || u.phase==Press)return;
    const auto& contact=a->collisionCheck.getOutput();
    if(contact.checkWallEx(a->direction))u.vx=0;
    if(u.phase==Rise && a->speed.y<=0) {
        a->addCollisionCheck();
        u.phase=Fall;
    }
    if(u.phase==Fall && oldY<=0 && contact.checkFoot()){
        a->speed.y=(-oldY+.1875f)*bounce(u.size);
        u.phase=Rebound;
    } else if(u.phase==Rebound && oldY<=0 && contact.checkFoot()){
        a->speed.y=0;
        u.phase=Brake; u.age=0;
    } else if(u.phase==Brake){
        if(++u.age>=brakeFrames){
            u.phase=Walk; u.frame=0;
            a->speed.x=(a->direction==Direction::cLeft?-1.f:1.f)*body(u.size).speed;
        }
        else u.vx*=float(brakeFrames-u.age)/float(brakeFrames-u.age+1);
    }
}

static unsigned roomTier(ActorMultiState* a){
    auto* info=StageInfo::instance();
    if(!info || !a || a->profileId!=ProfileId::Kuribo ||
       *reinterpret_cast<const u32*>(a)!=0x005c6da8)return 0;
    return tier(campaign::levelKey(),info->area);
}

static void fitIce(ActorBase* owner,ice::Target& target) {
    auto* a=static_cast<ActorMultiState*>(owner);
    const unsigned initial=roomTier(a);
    if(!initial)return;
    auto* u=lookup(a,initial);
    if(!u || u->size<=1)return;
    auto box=iceBox(u->size,a->direction==Direction::cLeft);
    target.kind=ice::Kind::Large;
    // Sim::freeze adds a 1.5px lip to each edge. Keep the original
    // strike test on the smaller active box and size only the frozen shell.
    target.body={a->position.x+box.x,a->position.y+box.y,box.radius-1.5f,box.height-3.f};
}

// Stock EAFF56C7 tail-calls Enemy::collisionGroundPound. Keep the sound,
// hit effect, score and combo through the native callback. Mark only this
// accepted Kuribo hit for the separate Wii HipSplit state.
mw_b(0x003d6f68)
bool hipAttack(ActorMultiState* a,ActorCollisionCheck* self,ActorCollisionCheck* other) {
    using Callback=bool(*)(ActorMultiState*,ActorCollisionCheck*,ActorCollisionCheck*);
    bool hit=reinterpret_cast<Callback>(0x003aca8c)(a,self,other);
    if(hit){
        const auto initial=roomTier(a);
        if(initial) {
            auto* u=lookup(a,initial);
            if(u && u->size>1)u->press(true);
        }
    }
    return hit;
}

// USA Gold Goomba onExecute. The original instruction EBFD4C9C calls
// the state manager at actor+0xFD8. All unrelated calls chain unmodified.
mw_bl(0x001e5538)
void execute(void* state) {
    auto* a=reinterpret_cast<ActorMultiState*>(static_cast<u8*>(state)-0xfd8);
    const unsigned size=roomTier(a);
    if(!size)return native(state);
    if(auto* u=lookup(a,size))update(a,state,*u);
    else native(state);
}
}
