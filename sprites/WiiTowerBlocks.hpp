#pragma once
#include "WiiItem.hpp"
#include "course/Course.h"

namespace wii_tower {
using campaign_item::RigidModel;
struct Mesh {
    const char* name;
    const char* path;
    unsigned bytes, vertices;
};
struct Site {
    unsigned short key, x, y;
    unsigned char zone, width, height, mesh;
};
}
#include "WiiTowerData.hpp"

namespace wii_tower {
static RigidModel models[sizeof(sites)/sizeof(*sites)];
static unsigned loaded;

static void fetch(ResourceMgr* mgr) {
    const unsigned key=campaign::levelKey();
    for(const auto& site:sites) {
        const unsigned bit=1u<<site.mesh;
        if(site.key!=key || (loaded&bit))continue;
        const auto& asset=meshes[site.mesh];
        RigidModel::load(mgr,asset.name,asset.path);
        loaded|=bit;
    }
}

static void clear() {
    for(auto& item:models)item.clear();
}

static void unload(ResourceMgr* mgr) {
    for(unsigned i=0;i<sizeof(meshes)/sizeof(*meshes);++i)
        if(loaded&(1u<<i))RigidModel::release(mgr,meshes[i].name);
    loaded=0;
}

static bool draw(ActorBase* actor) {
    if(!loaded || actor->profileId!=ProfileId::ObjPol || !Renderer::instance())return false;
    const auto key=campaign::levelKey();
    auto* stage=StageInfo::instance();
    if(!stage || stage->area!=0 || (key!=0x0116 && key!=0x0616))return false;
    // Gold ObjPol::onCreate copies the top-left corner at 0x003dd5d0.
    // The live corner moves, while the recorded one identifies the site.
    const auto* base=reinterpret_cast<const Vec3f*>(
        reinterpret_cast<const u8*>(actor)+0x1984);
    unsigned width=1+((actor->spriteData2>>8)&15);
    unsigned height=1+(actor->spriteData2&15);
    if(width<2)width=2;
    if(height<2)height=2;
    for(const auto& site:sites) {
        if(site.key!=key || site.zone!=stage->zone ||
           site.x!=base->x || site.y!=-base->y ||
           site.width!=width || site.height!=height)continue;
        auto& item=models[&site-sites];
        const auto& asset=meshes[site.mesh];
        if(!item.prepare(asset.name,asset.bytes,asset.vertices))return false;
        Mtx34 matrix;
        for(unsigned i=0;i<3;++i)
            for(unsigned j=0;j<3;++j)matrix.rows[i][j]=i==j?1.f:0.f;
        matrix.rows[0][3]=actor->position.x;
        matrix.rows[1][3]=actor->position.y;
        matrix.rows[2][3]=actor->position.z;
        item.submit(matrix);
        return true;
    }
    return false;
}
} // namespace wii_tower
