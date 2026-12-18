#pragma once
#include "WiiItem.hpp"

#include "WiiSign.hpp"
#include "WiiSignData.hpp"

namespace wii_sign {
using campaign_item::RigidModel;
static_assert(sizeof(art)/sizeof(*art)==8,"Direction pose table");
static RigidModel models[8][maxSigns];
static void fetch(ResourceMgr* mgr) {
    const auto key=campaign::levelKey();
    if(!key)return;
    unsigned mask=0;
    for(const auto& s:sites)if(s.level==key)mask|=1u<<s.pose();
    for(unsigned j=0;j<8;++j)if(mask&(1u<<j))
        RigidModel::load(mgr,art[j].key,art[j].path);
}
static void unload(ResourceMgr* mgr) {
    for(const auto& a:art)RigidModel::release(mgr,a.key);
}
static void clear() {
    for(auto& row:models)for(auto& m:row)m.clear();
}
static void draw() {
    const auto key=campaign::levelKey();
    if(!key || !Renderer::instance())return;
    auto* info=StageInfo::instance();
    auto* cam=BgScrollMgr::instance();
    if(!cam || !info)return;
    unsigned count[8]={};
    for(const auto& s:sites) {
        if(s.level!=key || s.area!=info->area || s.zone!=info->zone)continue;
        if(!s.visible(cam->screenCenterX,cam->screenCenterY,cam->screenWidth,cam->screenHeight))continue;
        const auto k=s.pose();
        if(count[k]>=maxSigns)continue;
        auto& object=models[k][count[k]++];
        if(!object.prepare(art[k].key,art[k].bytes,art[k].count))continue;
        Mtx34 m;
        m.rows[0][0]=1;m.rows[0][1]=0;m.rows[0][2]=0;m.rows[0][3]=s.x;
        m.rows[1][0]=0;m.rows[1][1]=1;m.rows[1][2]=0;m.rows[1][3]=s.rootY();
        m.rows[2][0]=0;m.rows[2][1]=0;m.rows[2][2]=1;m.rows[2][3]=s.depth();
        object.submit(m);
    }
}
} // namespace wii_sign
