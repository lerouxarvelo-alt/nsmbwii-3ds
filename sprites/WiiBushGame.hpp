#pragma once
#include "WiiItem.hpp"
#include "WiiBush.hpp"
#include "WiiBushData.hpp"

namespace wii_bush {
using campaign_item::RigidModel;
static_assert(sizeof(turns)/sizeof(*turns)==120,"Fruit bush sway");
static constexpr unsigned kinds=sizeof(art)/sizeof(*art);
static_assert(sizeof(bands)/sizeof(*bands)==kinds,"Fruit bush pool");
static RigidModel models[slots][2];
static unsigned loaded;
static void fetch(ResourceMgr* mgr) {
    const auto key=campaign::levelKey();
    if(!key)return;
    for(const auto& s:sites)if(s.level==key)loaded|=1u<<s.type;
    for(unsigned i=0;i<kinds;++i)if(loaded&(1u<<i))
        for(const auto& a:art[i])RigidModel::load(mgr,a.key,a.path);
}
static void unload(ResourceMgr* mgr) {
    for(unsigned i=0;i<kinds;++i)if(loaded&(1u<<i))
        for(const auto& a:art[i])RigidModel::release(mgr,a.key);
    loaded=0;
}
static void clear() {
    for(auto& row:models)for(auto& m:row)m.clear();
}
static void draw(unsigned tick) {
    if(!loaded || !Renderer::instance())return;
    const auto key=campaign::levelKey();
    auto* info=StageInfo::instance();
    auto* cam=BgScrollMgr::instance();
    if(!key || !cam || !info)return;
    unsigned count[kinds]={};
    const Turn& pose=turns[tick%120];
    const float c=pose.c*(1.f/32767.f);
    for(const auto& p:sites) {
        if(p.level!=key || p.area!=info->area || p.zone!=info->zone)continue;
        const auto& pool=bands[p.type];
        if(!p.visible(cam->screenCenterX,cam->screenCenterY,cam->screenWidth,cam->screenHeight,pool.radius))continue;
        if(count[p.type]>=pool.limit)continue;
        auto& pair=models[pool.first+count[p.type]++];
        for(unsigned i=0;i<2;++i) {
            const auto& a=art[p.type][i];
            if(!pair[i].prepare(a.key,a.bytes,a.count))continue;
            const float s=(i?-pose.s:pose.s)*(1.f/32767.f);
            Mtx34 m;
            m.rows[0][0]=c;m.rows[0][1]=-s;m.rows[0][2]=0;m.rows[0][3]=p.x+a.x;
            m.rows[1][0]=s;m.rows[1][1]=c;m.rows[1][2]=0;m.rows[1][3]=-float(p.bottom)+a.y;
            m.rows[2][0]=0;m.rows[2][1]=0;m.rows[2][2]=1;m.rows[2][3]=-2500.f+a.z;
            pair[i].submit(m);
        }
    }
}
} // namespace wii_bush
