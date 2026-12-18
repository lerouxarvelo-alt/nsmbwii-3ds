#pragma once
#include "course/Course.h"
#include "course/TileLayer.h"
#include "WiiTilt.hpp"
#include "WiiProp.hpp"
#include "WiiTiltData.hpp"
namespace wii_tilt {
static Travel rides[12];
static bool active,luigi,topHit;
static unsigned age,struck,roomKey,moveSound,stopSound;
static campaign_prop::Instance decks[12],rims[3][12],marks[3][12],buttons[3][5],emblems[3][5];

static void fetch(ResourceMgr* mgr) {
    if(campaign::levelKey()==0x0704)
        for(auto& mesh:models)mesh.load(mgr);
}
static void unload(ResourceMgr* mgr) {
    for(auto& mesh:models)mesh.unload(mgr);
}
static const Switch switches[]={{544,416},{4352,304},{4656,336},{5184,352},{5600,416}};

static void resetRoom(unsigned key) {
    for(auto& t:rides)t={};
    age=struck=moveSound=stopSound=0;
    luigi=active=topHit=false;
    roomKey=key;
}
static void clear() {
    resetRoom(0);
    for(auto& deck:decks)deck.clear();
    for(auto& row:rims)for(auto& rim:row)rim.clear();
    for(auto& row:marks)for(auto& mark:row)mark.clear();
    for(auto& row:buttons)for(auto& block:row)block.clear();
    for(auto& row:emblems)for(auto& mark:row)mark.clear();
}
static bool here(StageInfo* room) {
    if(!room || room->area || (room->zone!=0 && room->zone!=2))return false;
    const unsigned key=room->zone+1;
    if(roomKey!=key)resetRoom(key);
    return true;
}
static void tick(PlayerObject* p,bool isLuigi) {
    if(campaign::levelKey()!=0x0704 || !here(StageInfo::instance()))return;
    auto* layer=TileLayer::Layer1;
    if(!p || !layer || p->isInDemo)return;
    if(active && age<600)++age;
    if(moveSound)--moveSound;
    if(stopSound)--stopSound;
    const bool head=p->isNowBgCross(BgCross::cHead);
    const bool pound=p->isNowBgCross(BgCross::cFoot) &&
        (p->isStatus(PlayerStatus::cHipAttackFall) || p->isStatus(PlayerStatus::cHipAttackLand));
    for(unsigned i=0;i<5;++i) {
        const auto& sw=switches[i];
        if(p->position.x<sw.x-300 || p->position.x>sw.x+300)continue;
        u32 page=0;
        auto* ptr=layer->getTilePtr(sw.x,sw.top,&page);
        if(!page || !ptr || (*ptr!=idle && *ptr!=on))continue;
        if((!active || luigi!=isLuigi) && sw.touched(p->position.x,-p->position.y,head,pound)) {
#if TWIN_AMBIENT
            Vec3f pos(float(sw.x+8),float(-sw.top-8),p->position.z);
            if(active)playSfx(wii_ambient::RemoteControlOff,pos,false);
            playSfx(wii_ambient::RemoteControlOn,pos,false);
#endif
            age=0;
            active=true;luigi=isLuigi;struck=i;topHit=pound;
#ifdef TWIN_DEBUG
            campaign::trace("control",sw.x,sw.top,int(p->position.x),int(-p->position.y));
#endif
        }
        *ptr=active?on:idle;
    }
}
static float growth(){return active?grow[age<10?age:10]/1024.f:grow[0]/1024.f;}
static void draw(bool enabled,float depth,bool) {
    if(!enabled || campaign::levelKey()!=0x704 || !here(StageInfo::instance()))return;
    auto* cam=BgScrollMgr::instance();
    if(!cam)return;
    const unsigned mode=active?(luigi?2:1):0;
    const auto* art=models+1+4*mode;
    const float s=active?growth():1.f;
    for(unsigned i=0;i<5;++i) {
        auto& sw=switches[i];
        const float x=sw.x+8;
        float y=-sw.top-8;
        if(ice::absval(x-cam->screenCenterX)>220 || ice::absval(y-cam->screenCenterY)>150)continue;
        if(i==struck && active && age<10) {
            static constexpr unsigned char bump[10]={0,2,4,6,7,7,6,4,2,0};
            y+=topHit?-int(bump[age]):int(bump[age]);
        }
        buttons[mode][i].atPixels(art[2],x,y,depth-21.f);
        emblems[mode][i].atPixels(art[3],x,y,depth-5.f,s,s,s);
    }
}
static unsigned target(ActorBase* lift) {
    if(campaign::levelKey()!=0x704 || (lift->spriteData1&15)!=2)return 0;
    const unsigned id=lift->spriteData1>>4;
    return id<=12?id:0;
}
static bool deck(ActorBase* lift) {
    const unsigned id=target(lift);
    if(!id)return false;
    const float x=lift->position.x,y=lift->position.y-8,z=lift->position.z;
    const unsigned mode=active?(luigi?2:1):0;
    const auto* art=models+1+mode*4;
    decks[id-1].atPixels(models[0],x,y,z);
    rims[mode][id-1].atPixels(art[0],x,y,z);
    float s=growth();
    marks[mode][id-1].atPixels(art[1],x,y,z+16,s,s,s);
    return true;
}
static bool move(ActorBase* lift,unsigned held) {
    const auto id=target(lift);
    if(!id || !here(StageInfo::instance()))return false;
    auto* files=CourseData::instance();
    if(!files)return false;
    auto* data=files->getFile(0);
    if(!data || !data->paths || !data->pathNodes || data->pathsCount>255)return false;
    for(unsigned i=0;i<data->pathsCount;++i) {
        auto& path=data->paths[i];
        if(path.id!=id || path.startNode+unsigned(path.nodeCount)>data->pathNodesCount)continue;
        auto& travel=rides[id-1];
        auto* mgr=PlayerMgr::instance();
        auto* p=mgr?mgr->getPlayer():nullptr;
        int tilt=active && age>=ownershipDelay && p && !p->isInDemo?
            int(bool(held&TWIN_REMOTE_FORWARD))-int(bool(held&TWIN_REMOTE_REVERSE)):0;
        if(!travel.tick(data->pathNodes+path.startNode,path.nodeCount,tilt))return false;
        lift->position.x=travel.x;
        lift->position.y=-travel.y;
        if(travel.started || travel.stopped) {
#ifdef TWIN_DEBUG
            campaign::trace(travel.stopped?"rail stop":"rail start",id,age,
                int(travel.x),int(travel.y));
#endif
#if TWIN_AMBIENT
            auto* camera=BgScrollMgr::instance();
            if(camera && ice::absval(camera->screenCenterX-travel.x)<235 &&
               ice::absval(camera->screenCenterY+travel.y)<166) {
                unsigned& debounce=travel.started?moveSound:stopSound;
                if(!debounce) {
                    playSfx(travel.started?wii_ambient::RemoteSlide:wii_ambient::RemoteStop,lift->position,false);
                    debounce=3;
                }
            }
#endif
        }
        return true;
    }
    return false;
}
}

// The source deck spans 64 pixels and has four extra pixels of support on
// either side. Leave other lifts' setup and draw paths completely native.
mw_bl(0x0029b160)
void sorobanSupport(void* self,ActorBase* lift,void* config) {
    if(config && wii_tilt::target(lift)) {
        auto* endpoints=*reinterpret_cast<float**>(static_cast<u8*>(config)+16);
        if(endpoints && endpoints[0]==-32.f && endpoints[2]==32.f) {
            endpoints[0]=-36;endpoints[2]=36;
        }
    }
    reinterpret_cast<void(*)(void*,ActorBase*,void*)>(0x0029cc84)(self,lift,config);
}
mw_blne(0x0029afac)
void drawPlayerPlatform(void* data) {
    auto* lift=reinterpret_cast<ActorBase*>(static_cast<u8*>(data)-0xfec);
    if(!wii_tilt::deck(lift))reinterpret_cast<void(*)(void*)>(0x0033cd0c)(data);
}
