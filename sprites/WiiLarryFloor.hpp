#pragma once
// The five OBJ_LARRY blocks share one phase. Successive columns start
// half a turn apart. The first and last half-turns meet a flat floor.
#ifndef LARRY_FLOOR_HOST_TEST
#include "WiiLarryBlocks.hpp"
#include "collider/RectCollider.h"
#else
#include <cmath>
#endif

namespace larry_floor {
constexpr float flat=-496.f;
constexpr float center(unsigned index) { return 528.f+72.f*index; }
constexpr float width(unsigned index) { return index&1?80.f:64.f; }
constexpr unsigned column(float x) {
    return x<560.f?0u:x<640.f?1u:x<704.f?2u:x<784.f?3u:4u;
}
static float sine(unsigned phase) {
#ifdef LARRY_FLOOR_HOST_TEST
    return std::sin(float(phase&65535u)*6.28318530718f/65536.f);
#else
    return sead::Mathf::sinIdx(phase<<16);
#endif
}

struct Motion {
    enum State { Idle, Start, Loop, Stop };
    State state;
    unsigned angle,elapsed,magic;
    float shine,spin;
    bool ending;

    void glow(float v) {
        if(state==Idle && v>shine)shine=v>1.f?1.f:v;
    }
    void release() {
        if(state!=Idle)return;
        angle=0x4000;
        elapsed=0;
        ending=false;
        shine=1.f;
        state=Start;
    }
    void settle() {
        if(state!=Idle)ending=true;
    }
    void advance() {
        ++magic;
        if(state==Idle)return;
        const unsigned next=(angle+182u)&65535u;
        const bool crossed=((angle+0x4000u)^(next+0x4000u))&0x8000u;
        angle=next;
        float rate=1.f;
        if(state==Loop) {
            if(ending && crossed) {
                angle=angle<0x8000u?0x4000u:0xc000u;
                elapsed=0;
                state=Stop;
            }
        } else {
            elapsed+=182u;
            const float blend=elapsed<0x8000u?float(elapsed)/32768.f:1.f;
            if(state==Start) {
                rate=blend;
                shine=1.f-blend;
                if(crossed)state=Loop;
            } else {
                rate=1.f-blend;
                if(crossed) {
                    state=Idle;
                    ending=false;
                }
            }
        }
        spin+=rate;
        if(spin>=999.f)spin-=999.f;
    }
    float top(unsigned i) const {
        if(state==Idle)return flat;
        const unsigned phase=(angle+(i&1)*0x8000u)&65535u;
        float bias=0.f;
        if(state==Start)bias=i&1?8.f:-24.f;
        if(state==Stop) {
            // Enter the final half turn at an exact crest or trough.
            const unsigned entry=(phase-elapsed)&65535u;
            bias=entry==0x4000u?8.f:-24.f;
        }
        const float range=bias<0.f?32.f+bias:32.f-bias;
        return -480.f+bias+range*sine(phase);
    }
    float future(unsigned i,int ticks) const {
        if(!ticks)return top(i);
        if(state==Idle)return flat;
        // The Wii landing predictor uses the unrestricted movement wave.
        return -480.f+32.f*sine(angle+(i&1)*0x8000u+unsigned(ticks)*182u);
    }
};

static Motion motion;
static float top(unsigned i) { return i<5?motion.top(i):flat; }
static float future(unsigned i,int ticks) { return i<5?motion.future(i,ticks):flat; }
static float at(float x) { return top(column(x)); }
static bool still() { return motion.state==Motion::Idle; }

#ifndef LARRY_FLOOR_HOST_TEST
static bool active() {
    const auto* stage=StageInfo::instance();
    return campaign::levelKey()==0x0118 && stage && stage->area==1;
}
static void release() { if(active())motion.release(); }
static void settle() { if(active())motion.settle(); }
static void glow(float value) { if(active())motion.glow(value); }

struct Body {
    alignas(ActorBase) unsigned char storage[sizeof(ActorBase)];
    alignas(RectCollider) unsigned char shape[sizeof(RectCollider)];
    ActorBase* owner;
    RectCollider* rect;
    void clear() {
        if(!rect)return;
        auto* mgr=ActorBgCollisionMgr::instance();
        if(mgr && mgr->activeListContains(*rect))mgr->removeFromList(*rect);
        rect->RectCollider::~RectCollider();
        owner->ActorBase::~ActorBase();
        rect=nullptr;
        owner=nullptr;
    }
    void move(unsigned i,float y) {
        const Vec3f p(center(i),y-56.f,64.f);
        if(!rect) {
            auto* mgr=ActorBgCollisionMgr::instance();
            if(!mgr)return;
            auto& packet=*reinterpret_cast<ActorBase::CreateInfo* volatile*>(0x005e2cb8);
            auto* saved=packet;
            packet=nullptr;
            owner=::new(storage) ActorBase();
            packet=saved;
            owner->layer=0;
            owner->position=owner->lastPosition=p;
            const float w=width(i)*.5f;
            const RectCollider::Info info={Vec2f(0,0),Vec2f(0,0),
                                           Vec2f(-w,56.f),Vec2f(w,-56.f),0};
            rect=::new(shape) RectCollider();
            rect->setup(owner,info);
            rect->setType(BgCollision::TYPE_SOLID);
            mgr->addToList(*rect);
            return;
        }
        owner->lastPosition=owner->position;
        owner->position=p;
        rect->execute();
    }
};
static Body bodies[5];
static unsigned last;
static bool ready;
static void clear() {
    for(auto& item:bodies)item.clear();
    motion={};
    ready=false;
}
static void tick(unsigned frame) {
    if(!active()) {
        if(ready)clear();
        return;
    }
    if(ready && frame==last)return;
    last=frame;
    ready=true;
    motion.advance();
    for(unsigned i=0;i<5;++i)bodies[i].move(i,motion.top(i));
}
static void draw() {
    if(!active())return;
    for(unsigned i=0;i<5;++i)
        larry_blocks::draw(i,center(i),motion.top(i),64.f,motion.magic,motion.spin,motion.shine);
}
#endif
} // namespace larry_floor
