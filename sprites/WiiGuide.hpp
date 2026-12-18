#pragma once
#include "WiiProp.hpp"
namespace wii_guide {
struct Chunk {
    unsigned short stage;
    unsigned char area,slot;
    short x,y,dx,dy;
    campaign_prop::Mesh mesh;
};
}
#include "WiiGuideData.hpp"
namespace wii_guide {
// Each resource has its own render instance for the lifetime of a course.
// The table only reuses an index between stages, never within one stage.
static campaign_prop::Instance region[capacity];
static unsigned loaded;
static void fetch(ResourceMgr* mgr) {
    const auto level=campaign::levelKey();
    if(!level || !mgr || (loaded && loaded!=level))return;
    for(const auto& c:tracks)if(c.stage==level) {
        c.mesh.load(mgr);
        loaded=level;
    }
}
static void draw(bool show,float) {
    if(!show || !loaded || campaign::levelKey()!=loaded)return;
    auto* info=StageInfo::instance();
    auto* cam=BgScrollMgr::instance();
    if(!cam || !info)return;
    for(const auto& c:tracks) {
        if(c.stage!=loaded || c.area!=info->area || c.slot>=capacity)continue;
        if(ice::absval(c.x-cam->screenCenterX)>228+c.dx ||
           ice::absval(c.y+cam->screenCenterY)>165+c.dy)continue;
        // Gold draws LiftRail at depth 400. The guide belongs just
        // behind that deck, even if the player is on a separate plane.
        region[c.slot].atPixels(c.mesh,c.x,-c.y,364.f);
    }
}
static void clear(){for(auto& item:region)item.clear();}
static void unload(ResourceMgr* mgr) {
    for(const auto& c:tracks)if(c.stage==loaded)c.mesh.unload(mgr);
    loaded=0;
}
}
