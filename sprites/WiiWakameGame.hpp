#pragma once
#include "WiiItem.hpp"
#include "WiiWakame.hpp"
#include "WiiWakameData.hpp"

namespace wii_wakame {
using campaign_item::RigidModel;
static_assert(mesh.valid(),"Incorrect Wii sea plant model");
static constexpr unsigned siteCount=sizeof(sites)/sizeof(*sites);
static RigidModel plant;
static unsigned age[siteCount],last[siteCount];
static unsigned used;
static Pose poses[mesh.slots];
static bool loaded,pending;
static float centerX,centerY;

static void fetch(ResourceMgr* mgr) {
    const auto key=campaign::levelKey();
    for(const auto& s:sites)if(s.level==key) {
        RigidModel::load(mgr,mesh.key,mesh.path);
        loaded=true;
        return;
    }
}
static void unload(ResourceMgr* mgr) {
    if(loaded)RigidModel::release(mgr,mesh.key);
    loaded=false;
}
static void clear() {
    pending=false;
    used=0;
    for(unsigned i=0;i<siteCount;++i)age[i]=last[i]=0;
    plant.clear();
}
static void draw(unsigned tick) {
    if(!loaded || !Renderer::instance())return;
    auto* info=StageInfo::instance();
    auto* cam=BgScrollMgr::instance();
    if(!info || !cam)return;
    const auto key=campaign::levelKey();
    const float cx=cam->screenCenterX,cy=cam->screenCenterY;
    used=0;
    for(unsigned i=0;i<siteCount && used<mesh.slots;++i) {
        const auto& s=sites[i];
        if(s.level!=key || s.area!=info->area || s.zone!=info->zone ||
           !s.visible(cx,cy,cam->screenWidth,cam->screenHeight))continue;
        if(tick!=last[i]) {
            age[i]=tick-last[i]==1?age[i]+1:0;
            last[i]=tick;
        }
        poses[used++]={&s,s.phase(tick,age[i])};
    }
    if(!used || !plant.prepare(mesh.key,mesh.bytes,mesh.points*mesh.slots))return;
    centerX=cx;centerY=cy;
    Mtx34 m;
    m.rows[0][0]=1;m.rows[0][1]=0;m.rows[0][2]=0;m.rows[0][3]=cx;
    m.rows[1][0]=0;m.rows[1][1]=1;m.rows[1][2]=0;m.rows[1][3]=cy;
    m.rows[2][0]=0;m.rows[2][1]=0;m.rows[2][2]=1;m.rows[2][3]=-200.f;
    pending=true;
    plant.submit(m);
}

// The draw-list hook fences the previous GPU read before this update.
// Leave native backing, indices, UVs, colour and texture handles intact.
static void commit() {
    if(!pending)return;
    pending=false;
    if(!plant.object || !plant.valid(mesh.bytes,mesh.points*mesh.slots) ||
       reinterpret_cast<const u32*>(plant.src)[0x9e4/4]!=mesh.vertex-0x9e4)return;
    auto* rest=reinterpret_cast<const short*>(plant.src+mesh.rest);
    auto* keys=reinterpret_cast<const short*>(plant.src+mesh.track);
    auto* vertex=reinterpret_cast<float*>(plant.src+mesh.vertex);
    for(unsigned i=0;i<used;++i)
        poses[i].write(vertex+i*mesh.points*9,rest,keys,centerX,centerY);
    for(unsigned i=used*mesh.points;i<mesh.slots*mesh.points;++i) {
        float* v=vertex+i*9;
        v[0]=v[1]=v[2]=0;
    }
}
} // namespace wii_wakame
