#pragma once
#include "WiiCrystalCoin.hpp"

namespace wii_crystal_pow {
// Every live t253 has a single native ActorCoinAngle. A slot holds only
// an ID and its free-fall state, never a pointer into the actor pool.
static Drop slots[20];
static unsigned taken;
static void clear() {
    for(auto& d:slots)d={};
    taken=0;
}
static void burst() {
    if(!wii_crystals::cave())return;
    auto* mgr=CourseActorMgr::instance();
    auto* camera=BgScrollMgr::instance();
    if(!mgr || !camera)return;
    unsigned seen=0;
    const auto kind=ProfileId::ActorCoinAngle;
    for(auto* a=mgr->searchByProfileId(kind);a && seen<32;a=mgr->searchByProfileId(kind,a)) {
        ++seen;
        const auto& p=a->position;
        if(!ready(a) || !a->movementId || !a->visible ||
           ice::absval(p.x-camera->screenCenterX)>272.f ||
           ice::absval(p.y-camera->screenCenterY)>224.f)continue;
        const int id=a->getId().getValue();
        bool exists=false;
        for(unsigned i=0;i<taken;++i)if(slots[i].id==id)exists=true;
        if(exists || taken>=20)continue;
        auto& d=slots[taken++];
        d.launch(id,p.x,p.y,a->rotation.z>>16,unsigned(id)^wii_crystals::age);
    }
#if TWIN_CRYSTAL_TRACE
    campaign::trace("crystal POW",seen,taken,wii_crystals::age,0);
#endif
}

// The native pivot stores a rotating brick's bottom center. Add half
// of its normal for the square's center before testing the top edge.
static wii_crystals::Landing deck(const Drop& d) {
    wii_crystals::Landing floor{};
    const float x=d.x,sole=d.y-8.f;
    for(unsigned i=0;i<wii_crystals::count;++i) {
        const auto& body=wii_crystals::bodies[i];
        if(body.solid)
            floor.test(wii_crystals::sites[i],body.previous,body.pose,
                       x,sole,.25f,d.vx,d.vy,false);
    }
    auto* mgr=CourseActorMgr::instance();
    if(!mgr)return floor;
    constexpr wii_crystals::Site square={0,0,0,0,8,8,0,0};
    const auto kind=ProfileId::ActorBlockRengaAngle;
    unsigned seen=0;
    for(auto* block=mgr->searchByProfileId(kind);block && seen<24;
        block=mgr->searchByProfileId(kind,block)) {
        ++seen;
        const auto& p=block->position;
        if(!ready(block) || !block->visible ||
           ice::absval(p.x-x)>16 || ice::absval(p.y+16-sole)>12)continue;
        wii_crystals::Pose pose;
        pose.set(square,block->rotation.z>>16);
        pose.x=p.x-8*pose.s;
        pose.y=p.y+8*pose.c;
        auto previous=pose;
        previous.x+=block->lastPosition.x-p.x;
        previous.y+=block->lastPosition.y-p.y;
        floor.test(square,previous,pose,x,sole,.25f,d.vx,d.vy,false);
    }
    return floor;
}

static void step(Drop& d,ActorBase* a) {
    if(d.tick!=wii_crystals::age) {
        d.tick=wii_crystals::age;
        d.gravity();
        const float side=d.vx<0?-6.f:6.f;
        if(d.vx && game.tile(d.x+d.vx+side,d.y)==ice::Tile::Solid)d.vx=-d.vx;
        d.x+=d.vx;
        float floor=0;
        float sole=d.y-8.f;
        bool landed=false;
        if(d.vy<=0) {
            auto moving=deck(d);
            if(moving.found) {
                floor=moving.y;
                if(d.bounces>=2)d.x=moving.x;
                landed=true;
            }
            for(float next=sole;!landed && next>sole+d.vy;) {
                const float height=ice::maxf(next-1.f,sole+d.vy);
                ice::Tile t=game.tile(d.x,height);
                if(t!=ice::Tile::Air && t!=ice::Tile::Underside) {
                    floor=next;
                    landed=true;
                    break;
                }
                next=height;
            }
        }
        if(landed) {
            d.y=floor+8.f;
#if TWIN_AMBIENT
            if(!d.bounces)playSfx(wii_ambient::CoinBound,Vec3f(d.x,d.y,a->position.z),false);
#endif
            d.land();
        } else d.y+=d.vy;
        d.finish();
#if TWIN_CRYSTAL_TRACE
        if(&d==slots && !(d.life%20))
            campaign::trace("crystal drop",d.life,int(d.x),int(-d.y),d.bounces);
#endif
    }
    a->position.x=d.x;
    a->position.y=d.y;
    a->rotation.z=int(unsigned(d.turn)<<16);
    a->visible=d.shown();
    if(!d.life)a->deleteLater=true;
}

static void afterPivot(ActorBase* a) {
    if(!taken || !wii_crystals::cave())return;
    for(unsigned i=0;i<taken;++i) {
        auto& d=slots[i];
        if(a->getId().getValue()==d.id) {
            step(d,a);
            return;
        }
    }
}
} // namespace wii_crystal_pow

// 0x002e1c60 ActorCoinAngle::onExecute. Replace a detached actor's
// transform once per course tick before the native coin's collision pass.
mw_bl(0x002E1D20)
void wiiCrystalFallingCoin(void* animator) {
    auto* a=reinterpret_cast<ActorBase*>(static_cast<u8*>(animator)-0xff8);
    wii_crystal_pow::afterPivot(a);
    reinterpret_cast<void(*)(void*)>(0x003241E8)(animator);
}
