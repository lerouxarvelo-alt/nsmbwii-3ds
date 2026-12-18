#pragma once
#include "WiiLarryFloor.hpp"
#ifndef LARRY_FLOOR_HOST_TEST
#include "math/RNG.h"
#endif

namespace larry_jump {
constexpr float acceleration=-.1875f, terminal=-4.f;
constexpr float launch(bool high,bool last) {
    return 5.5f + (high ? 1.f : 0.f) + (last ? 1.f : 0.f);
}

// d_en_boss 0x5200 checks the left neighbor first. A tie retains it.
static unsigned neighbor(unsigned from, float player) {
    if(!from)return 1;
    if(from>=4)return 3;
    return player<=larry_floor::center(from) ? from-1 : from+1;
}

// Wii 0x50d0 searches the descending arc against OBJ_LARRY's forecast,
// then uses a constant horizontal speed for all frames of that arc.
struct Flight {
    unsigned to,ticks;
    float vx,vy;
};
static Flight predict(float x,float y,float player,bool high,bool last) {
    const unsigned to=neighbor(larry_floor::column(x), player);
    const float vy=launch(high,last);
    float v=vy;
    unsigned n=0;
    do {
        v+=acceleration;
        if(v<terminal)v=terminal;
        y+=v;
        ++n;
    } while(n<160 && (v>0.f || y>larry_floor::future(to,n)));
    return {to,n,(larry_floor::center(to)-x)/float(n),vy};
}

#ifndef LARRY_FLOOR_HOST_TEST
constexpr u32 start=0x00606818u, airborne=0x00606838u;
constexpr u32 land=0x00605820u, ready=0x00605844u;
struct Series {
    unsigned id,health,remaining,launched;
    bool repeat;
};
static Series series;
static ActorMultiState* actor() {
    if(!larry_floor::ready || !larry_floor::active())return nullptr;
    auto* actors=CourseActorMgr::instance();
    auto* a=actors ? actors->searchByProfileId(ProfileId::Larry) : nullptr;
    return a && a->profileId==ProfileId::Larry &&
           *reinterpret_cast<u32*>(a)==0x005c4078u
           ? static_cast<ActorMultiState*>(a) : nullptr;
}

// Gold has now prepared its launch animation and initialized the old
// castle's fixed diagonal. Replace only this jump's physics.
mw_bl(0x003b95e8)
void begin(ActorBase* boss,void (*native)(ActorBase*)) {
    native(boss);
    auto* a=actor();
    if(a!=boss)return;
    auto* mgr=PlayerMgr::instance();
    auto* p=mgr ? mgr->getPlayer(0) : nullptr;
    if(!a || !p)return;
    const auto state=u32(a->getCurrentStateID());
    if(state!=start && state!=airborne)return;
    const auto hp=campaign::at<u32>(a,0x1060);
    const auto step=campaign::at<u32>(a,0x1064);
    if(!hp || !step)return;
    const auto id=a->getId().getValue();
    const auto t=larry_floor::motion.magic;
    if(!series.repeat || series.id!=id || series.health!=hp ||
       t-series.launched>200 || !series.remaining) {
        // DOL 0x800ab7d8 draws one to three hops. The final one is higher.
        series.remaining=1+randU32(3);
    }
    series.id=id;
    series.health=hp;
    series.repeat=false;
    series.launched=t;
    const Flight f=predict(a->position.x,a->position.y,p->position.x,
                           series.remaining==1,hp<=step);
    --series.remaining;
    a->speed.x=f.vx;
    a->speed.y=f.vy;
    a->accelerationY=acceleration;
    a->targetSpeedY=terminal;
    campaign::at<float>(a,0x23fc)=larry_floor::center(f.to);
    campaign::at<float>(a,0x2400)=larry_floor::future(f.to,f.ticks);
    campaign::at<u32>(a,0x2450)=0;
}

mw_bl(0x003b85dc)
int landed(void* clip) {
    int done=reinterpret_cast<int(*)(void*)>(0x00495728)(clip);
    if(!done)return 0;
    auto* a=actor();
    if(!a || u32(a->getCurrentStateID())!=land ||
       series.id!=a->getId().getValue() || series.health!=campaign::at<u32>(a,0x1060) ||
       larry_floor::motion.magic-series.launched>180)return done;
    void* model=campaign::at<void*>(a,0x1074);
    auto** lists=model ? campaign::at<void**>(model,32) : nullptr;
    if(!lists || lists[0]!=clip)return done;
    series.repeat=series.remaining!=0;
    const auto next=series.repeat ? start : ready;
    a->changeState(*reinterpret_cast<const StateID*>(next));
    return 0;
}
#endif
} // namespace larry_jump
