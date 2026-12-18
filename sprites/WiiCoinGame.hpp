#pragma once
#include "WiiCoin.hpp"
#include "WiiCoinData.hpp"

namespace wii_coins {
static constexpr unsigned danceTag=0x574d0000,orbitTag=0x574f0000;
static constexpr unsigned maxHills=44,maxRings=74;
static_assert(sizeof(sites)/sizeof(*sites)==434,"Wii actor coin coverage");
static_assert(sizeof(rings)/sizeof(*rings)==176,"Wii hill coin coverage");
static_assert(sizeof(steps)/sizeof(*steps)==482,"Wii dance poses");

// The normal ActorCoin is responsible for collision with the player, shell
// and other collectors, the point award, the HUD and the 100-coin life.
// Orbit coins have no fixed course coordinate. Only their unique IDs survive
// across frames. Moving a parent offscreen must not count as a collection.
struct Orbit {
    int id;
    bool live,taken;
    void retire() {
        if(!live)return;
        auto* mgr=CourseActorMgr::instance();
        auto* a=mgr ? mgr->searchById(ActorUniqueID(id)) : nullptr;
        if(a && !a->isDeleteRequested())a->requestDelete();
        live=false;
    }
    void place(unsigned n, const Point& p, const BgScrollMgr& camera, unsigned layer) {
        if(taken)return;
        const float dx=p.x-camera.screenCenterX,dy=p.y-camera.screenCenterY;
        const float w=camera.screenWidth*.5f+28, h=camera.screenHeight*.5f+28;
        if(dx<-w || dx>w || dy<-h || dy>h || game.tile(p.x,p.y)==ice::Tile::Solid) {
            retire();
            return;
        }
        auto* mgr=CourseActorMgr::instance();
        if(!mgr)return;
        if(!live) {
            ActorBase::CreateInfo info{};
            info.profileId=ProfileId::ActorCoin;
            info.actorInfo=reinterpret_cast<ActorInfo*>(0x00578f20);
            info.spriteData2=orbitTag|n;
            info.position=Vec3f(p.x,p.y,500.f);
            info.layer=layer;
            auto* a=mgr->create(&info);
            if(!a)return;
            id=a->getId().getValue();
            live=true;
#if TWIN_COIN_TRACE
            campaign::trace("orbit new", n,id,int(p.x),int(-p.y));
#endif
            return;
        }
        auto* a=mgr->searchById(ActorUniqueID(id));
        if(!a || a->isDeleteRequested()) {
            live=false;
            taken=true;
#if TWIN_COIN_TRACE
            campaign::trace("orbit gone", n,id,int(p.x),int(-p.y));
#endif
            return;
        }
        if(!a->isActorActive())return;
        a->lastPosition=a->position;
        a->position.x=p.x;
        a->position.y=p.y;
    }
};

static struct {
    const Room* room;
    unsigned key,area,zone,age;
    Dance dance;
    Applause applause;
    Orbit orbiters[maxRings];
    unsigned short turn[maxHills];
    short speed[maxHills];
} scene;

static void clear() {
    if(scene.room)for(unsigned i=0;i<scene.room->nRings;++i)scene.orbiters[i].retire();
    scene={};
}

static void enter(unsigned key,unsigned area,unsigned zone) {
    if(key==scene.key && area==scene.area && zone==scene.zone)return;
    clear();
    scene.key=key;
    scene.area=area;
    scene.zone=zone;
    for(const auto& r:rooms) {
        if(key!=r.key || area!=r.area || zone!=r.zone)continue;
        if(r.nHills>maxHills || r.nRings>maxRings)return;
        scene.room=&r;
        for(unsigned i=0;i<r.nHills;++i)
            scene.speed[i]=short(hills[r.hill+i].speed());
#if TWIN_COIN_TRACE
        campaign::trace("coin enter",key,area,zone,r.count);
#endif
        return;
    }
}

static void collect(const Vec2f& p,unsigned kind) {
    const Room* r=scene.room;
    if(!r || scene.key!=campaign::levelKey())return;
    auto& ap=scene.applause;
    bool changed=false;
    if(kind==0 && r->quota)changed=ap.normal(sites+r->first,r->count,p.x,p.y);
    if(kind==2 && r->nBlue)changed=ap.switched(blue+r->blue,r->nBlue,int(p.x)>>4,int(-p.y)>>4);
#if TWIN_COIN_TRACE
    campaign::trace("coin take",kind,int(p.x),int(-p.y),ap.blueCount+ap.normalCount);
#endif
    if(!changed || !ap.complete(*r))return;
#if TWIN_AMBIENT
    playSfx(wii_ambient::CoinClap,Vec3f(p.x,p.y,game.z),false);
#endif
#ifdef TWIN_DEBUG
    campaign::trace("coin clap",scene.key,scene.zone,ap.normalCount,ap.blueCount);
#endif
}

static void danceStep(const Room& r) {
    // Gold exposes a numbered beat and a separate vocal cue. The
    // controller consumes the numbered beat, including silent downbeats.
    auto* state=*reinterpret_cast<void**>(0x005e75f0);
    const unsigned beat=state ? reinterpret_cast<unsigned(*)(void*)>(0x004adb00)(state) : 0;
    scene.dance.tick(r.bpm,beat!=0);
#if TWIN_COIN_TRACE
    const unsigned cue=state ? reinterpret_cast<unsigned(*)(void*)>(0x004adb44)(state) : 0;
    auto* audio=*reinterpret_cast<unsigned char**>(0x005e3058);
    if(beat || cue || scene.age<5)
        campaign::trace("coin beat",scene.age,beat,cue,audio ? *reinterpret_cast<unsigned short*>(audio+64) : 0);
#endif
}

static void updateSites(const Room& r) {
    auto* mgr=CourseActorMgr::instance();
    if(!mgr || (!r.bpm && !r.nBolts && !r.quota))return;
    auto* a=mgr->searchByProfileId(ProfileId::ActorCoin);
    bool sample=true;
    for(unsigned n=0;a && n<128;++n,a=mgr->searchByProfileId(ProfileId::ActorCoin,a)) {
        const unsigned word=a->spriteData2;
        if((word&0xffffff00u)!=(danceTag|(r.zone<<8)) || a->isDeleteRequested())continue;
        const unsigned index=word&255;
        if(index>=r.count)continue;
        const auto& spec=sites[r.first+index];
        Point at={};
#if TWIN_BOLT_MUSHROOMS
        if(spec.mode==6)at.y=wii_bolts::coin(spec.owner);
#endif
        if(spec.mode==4 || spec.mode==7)at=scene.dance.at(steps,spec.mode==7);
#if TWIN_COIN_TRACE
        if(sample && (!(scene.age&15) || scene.age==1)) {
            sample=false;
            campaign::trace("coin base",index,int(spec.x),int(spec.y),spec.mode);
            campaign::trace("coin move",scene.age,int(a->position.x),int(-a->position.y),int(at.x*16));
        }
#endif
        if(spec.mode==8)continue;
        a->lastPosition=a->position;
        a->position.x=spec.x+at.x;
        a->position.y=-float(spec.y)+at.y;
    }
    (void)sample;
}

static void tick(PlayerObject* p) {
    const auto key=campaign::levelKey();
    auto* info=StageInfo::instance();
    if(!key || !info) {if(scene.key)clear();return;}
    enter(key,info->area,info->zone);
    if(!scene.room)return;
    ++scene.age;
    const auto& r=*scene.room;
    if(r.bpm)danceStep(r);
    if(r.count)updateSites(r);
    for(unsigned i=0;i<r.nHills;++i)scene.turn[i]+=scene.speed[i];
    auto* camera=BgScrollMgr::instance();
    if(!r.nRings || !camera)return;
    for(unsigned i=0;i<r.nRings;++i) {
        const auto& spec=rings[r.ring+i];
        const unsigned turn=scene.turn[spec.parent-r.hill];
        const Point point=orbit(hills[spec.parent],spec,turn);
        scene.orbiters[i].place(i,point,*camera,p->layer);
    }
}
}

// Actor pickups and the tile path share Gold's native collection function.
// Always run it once, including outside the Wii campaign.
#define WII_COIN_COLLECT(name) \
void name(void* mgr,const Vec2f& at,int player,unsigned kind) { \
    reinterpret_cast<void(*)(void*,const Vec2f&,int,unsigned)>(0x0025199c)(mgr,at,player,kind); \
    wii_coins::collect(at,kind); \
}
mw_bl(0x0044a494)
WII_COIN_COLLECT(wiiCoinTouch)
mw_bl(0x0044baf0)
WII_COIN_COLLECT(wiiCoinGrab)
mw_bl(0x00250b44)
WII_COIN_COLLECT(wiiCoinTile)
#undef WII_COIN_COLLECT
