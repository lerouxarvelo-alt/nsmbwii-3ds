#pragma once
#include "effect/Effect.h"
#include "effect/PtclMgr.h"

// Every iceball owns exactly one engine effect. The native system resolves
// the stock particle textures. The private SPBD set owns its own palette.
namespace frostrender {
using System=sead::ptcl::PtclSystem;
using Handle=sead::ptcl::Handle;
constexpr unsigned set=302;
inline System* systemFor(PtclMgr* owner) {
    // USA Gold PtclMgr::createEmitterSet uses mPtclSystem at 0x14.
    if(!owner)return nullptr;
    auto* sys=*reinterpret_cast<System**>(reinterpret_cast<u8*>(owner)+0x14);
    if(!sys || !sys->mResource)return nullptr;
    auto* resource=sys->mResource[0];
    if(!resource || !resource->mHeader || !resource->mResEmitterSetTbl)return nullptr;
    auto* h=static_cast<const u32*>(resource->mHeader);
    if(h[0]!=0x44425053 || h[1]!=11 || h[2]!=set+1 ||
        h[4]!=0x73280 || h[5]!=0x51e80 || h[8+set*7]!=0x5ab0c1ce)return nullptr;
    return resource->mResEmitterSetTbl[set].numEmitter==4?sys:nullptr;
}
struct Live {
    alignas(Effect) u8 buffer[sizeof(Effect)];
    Effect* fx;
    System* owner;
    bool visible() const {return fx && owner && owner==systemFor(PtclMgr::instance()) && fx->isAlive();}
    void end() {
        if(visible())fx->kill();
        fx=nullptr;
        owner=nullptr;
    }
    void tick(const ice::Shot& ball,float z) {
        if(!ball.life) {if(fx)end();return;}
        auto* sys=systemFor(PtclMgr::instance());
        if(!sys){fx=nullptr;owner=nullptr;return;}
        const Vec3f pos(ball.drawX(),ball.drawY(),z);
        const float size=ball.castScale();
        const Vec3f scale(size,size,size);
        if(fx && (owner!=sys || !fx->isAlive()))end();
        if(!fx) {
            auto* handle=new(buffer)Effect();
            // Same world group and mask as BR_Cm_Fireball in solo mode.
            // Use the set index directly. Leave the 524 regular effect
            // parameters alone, including the gold and silver fireballs.
            using Spawn=bool(*)(System*,Handle*,const Mtx34*,u32,u32,u32,s32);
            Mtx34 m;m.identity();m.setTranslation(pos.x,pos.y,pos.z);
            if(!reinterpret_cast<Spawn>(0x0046B710)(sys,&handle->getHandle(),&m,set,0,0,-1))return;
            fx=handle;
            owner=sys;
        }
        if(!fx->update(&pos,nullptr,&scale))end();
    }
};
static Live live[ice::maxShots];
inline void clear() {for(auto& l:live)l.end();}
inline void tick(const ice::Sim& sim,float z) {
    for(int i=0;i<ice::maxShots;++i)live[i].tick(sim.shots[i],z);
}
}
