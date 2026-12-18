#pragma once
#include "WiiItem.hpp"
#include "WiiIceSolid.hpp"
#include "WiiFloeData.hpp"

namespace wii_floe {
using campaign_item::RigidModel;
static_assert(sizeof(routes)/sizeof(*routes)==count,"Expected all ice shelf paths");
static wii_surface::Solid supports[count];
static RigidModel models[count];

static void fetch(ResourceMgr* mgr) {
    auto key=campaign::levelKey();
    if(key!=0x0303 && key!=0x0304)return;
    for(auto& s:shapes)if(s.mask&(1u<<(key&15)))RigidModel::load(mgr,s.name,s.path);
}
static void unload(ResourceMgr* mgr) {
    for(auto& s:shapes)RigidModel::release(mgr,s.name);
}
static void clear() {
    for(auto& b:supports)b.clear();
    for(auto& m:models)m.clear();
    for(auto& s:active)s={};
}
static void tick(PlayerObject* p) {
    auto key=campaign::levelKey();
    if((key!=0x0303 && key!=0x0304) || !p)return;
    auto* room=StageInfo::instance();
    if(!room)return;
    for(unsigned i=0;i<count;++i) {
        const auto& r=routes[i];
        auto& b=active[i];
        auto& body=supports[i];
        if(!r.matches(key,room->area,room->zone)) {
            if(b.route){body.clear();b={};}
            continue;
        }
        if(!b.route)b.start(r,p->layer);
        else b.step();
        const float hh=r.shape->height*.5f;
        body.move(b.center(),-b.y-hh,p->position.z,b.layer,b.half(),hh);
    }
}

static void draw(bool playing,float z) {
    if(!playing || !Renderer::instance())return;
    auto key=campaign::levelKey();
    if(key!=0x0303 && key!=0x0304)return;
    auto* room=StageInfo::instance();
    auto* camera=BgScrollMgr::instance();
    if(!room || !camera)return;
    for(unsigned i=0;i<count;++i) {
        const auto& r=routes[i];
        const auto& b=active[i];
        const auto& s=*r.shape;
        if(!b.route || !r.matches(key,room->area,room->zone) ||
           ice::absval(b.center()-camera->screenCenterX)>camera->screenWidth*.5f+b.half()+20 ||
           -b.y<camera->screenBottom-20 || -b.bottom()>camera->screenTop+20)continue;
        if(!models[i].prepare(s.name,s.bytes,s.vertices))continue;
        Mtx34 m;
        const unsigned sway=r.wobble?b.phase:0;
        b.pose(m.rows,pitch[sway],(s.lowYaw?lowYaw:yaw)[b.phase&63],roll[sway],z-10);
        // Gold's stage camera sits much closer than the Wii camera. Keep
        // depth on the terrain side of the player's sprite and water plane.
        for(int j=0;j<3;++j)m.rows[2][j]*=.10f;
        models[i].submit(m);
    }
}
} // namespace wii_floe
