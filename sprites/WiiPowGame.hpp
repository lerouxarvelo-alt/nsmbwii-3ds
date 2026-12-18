#pragma once
// Included after the actor accessors. No native actor pointer survives a tick.
#include "WiiPowData.hpp"
#if TWIN_CRYSTAL_POW
namespace wii_crystal_pow { static void clear(); static void burst(); }
#endif
namespace wii_pow {
constexpr unsigned count=sizeof(places)/sizeof(*places);
static_assert(count==31,"Unexpected blue POW count");
static Drop drops[3];
static Impact impact;
static bool active;
static campaign_prop::Instance modelsInRoom[5];
static bool here(const Place& place,unsigned level,const StageInfo* info) {
    return info && place.level==level && place.area==info->area && place.zone==info->zone;
}
static void fetch(ResourceMgr* mgr) {
    for(const auto& place:places)if(place.level==campaign::levelKey()){
        models[0].load(mgr);break;
    }
}
static void unload(ResourceMgr* mgr){models[0].unload(mgr);}
static void clear() {
    for(auto& model:modelsInRoom)model.clear();
    for(auto& d:drops)d={};
#if TWIN_CRYSTAL_POW
    wii_crystal_pow::clear();
#endif
    impact={};active=false;
}
static void burst(const ice::Box& b,float z) {
    impact.start(b);
#if TWIN_CRYSTAL_POW
    wii_crystal_pow::burst();
#endif
    const Vec3f where(b.x,b.y+8,z);
    spawnEffect(BR_Oj_ShockWave,where);
    playSfx(SE_O_BlockPow_HIT,where,false);
    if(auto* shake=QuakeMgr::instance())
        shake->doQuake(QuakeMgr::ShockType_Common,QuakeMgr::Shock_Camera,QuakeMgr::QuakeFlag_ImpactLarge);
    auto* mgr=CourseActorMgr::instance();
    if(!mgr)return;
    auto* cam=BgScrollMgr::instance();
    auto* coin=mgr->searchByProfileId(ProfileId::CollectionCoin);
    unsigned seen=0,triggered=0;
    for(;coin && seen<16;++seen,coin=mgr->searchByProfileId(ProfileId::CollectionCoin,coin)){
        if(coin->spriteData2!=coinTag || !ready(coin))continue;
        const unsigned i=(coin->spriteData1>>12)&3;
        if(i>=3 || (cam && ice::absval(coin->position.x-cam->screenCenterX)>264))continue;
        auto& d=drops[i];
        d.start(coin->getId().getValue());++triggered;
#ifdef TWIN_DEBUG
        campaign::trace("POW coin",i,int(coin->position.x),int(-coin->position.y),d.id);
#endif
    }
#ifdef TWIN_DEBUG
    campaign::trace("POW",int(b.x),int(-b.y),seen,triggered);
#endif
}
template<class World> void update(World& w,ice::Player& p,bool head) {
    const unsigned level=campaign::levelKey();
    if(!level){active=false;return;}
    auto* info=StageInfo::instance();
    active=false;
    if(impact.age && ++impact.age>20)impact={};
    for(auto& d:drops)if(d.frames) {
        auto* coin=actor(d.id);
        if(!ready(coin) || coin->profileId!=ProfileId::CollectionCoin ||
           coin->spriteData2!=coinTag) {d={};continue;}
        d.step(w,coin->position.x,coin->position.y);
#ifdef TWIN_DEBUG
        if(!d.frames || (d.frames%20)==0)
            campaign::trace("POW fall",d.id,int(coin->position.x),int(-coin->position.y),d.frames);
#endif
    }
    for(const auto& place:places) {
        if(!here(place,level,info))continue;
        active=true;
        auto cell=place.cell();
        if(ice::absval(cell.x+8-p.body.x)>p.body.r+12.f)continue;
        auto* tile=w.cell(cell);
        if(!tile || (*tile&0x7ff)!=unit)continue;
        const auto b=cell.box();
        float dx=ice::absval(b.x-p.body.x);
        if(dx<8+p.body.r && ((head && ice::absval(p.body.top()-b.y)<=5) ||
              ((p.pound||p.invincible) && ice::absval(p.body.y-b.top())<=6))) {
            *tile=0;burst(b,w.z);continue;
        }
        if(grab(w,sim,p,cell)){
#ifdef TWIN_DEBUG
            campaign::trace("POW pickup",level,place.x,place.y,p.hold);
#endif
        }
    }
}
template<class World> void draw(const World& w,bool show) {
    if(!active || !show || !Renderer::instance())return;
    unsigned used=0;
    auto* info=StageInfo::instance();
    auto* camera=BgScrollMgr::instance();
    auto put=[&](float x,float y,float z,float scale) {
        if(!camera || used>=5 || ice::absval(camera->screenCenterX-x)>224 ||
           ice::absval(camera->screenCenterY-y)>173)return;
        modelsInRoom[used++].put(models[0],x,y,z,scale,scale,scale);
    };
    const auto level=campaign::levelKey();
    for(const auto& place:places) {
        if(!here(place,level,info))continue;
        auto c=place.cell();
        auto* tile=w.cell(c);
        if(tile && (*tile&0x7ff)==unit)put(c.x+8,-c.depth-16,w.z-12,1);
    }
    for(auto& b:sim.blocks)if(lifted(b) && b.active())put(b.body.x,b.body.y,w.z+18,1);
    if(impact.age){
        auto frame=recoil[impact.age-1];
        put(impact.x,impact.y+frame.lift/1024.f,w.z+24,frame.scale/1024.f);
    }
}
}
