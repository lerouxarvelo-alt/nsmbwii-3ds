#pragma once
#include "WiiItem.hpp"
#include "WiiPalm.hpp"
#include "WiiPalmData.hpp"
#include "collider/LineCollision.h"

// A tagged lift owns the collider, its registration and disposal as usual.
// Give it the four authored points instead of a single flat line. The
// backing store is non-owning, exactly like Gold's PolylineCollision.
// It must survive teardown even if the course's model cache is gone.
namespace wii_palms {
using campaign_item::ItemModel;
struct LineStorage {
    alignas(Vec2f) u8 points[sizeof(Vec2f)*4];
    alignas(BasicRideLine) u8 segments[sizeof(BasicRideLine)*6];
    void bind(LineCollision* line) {
        struct Buffer {int count;void* ptr;};
        static_assert(sizeof(Buffer)==8 && sizeof(LineCollision)==0x154 &&
                      sizeof(BasicRideLine)==0x20,"US Gold line layout");
        for(unsigned i=0;i<6;++i)new(segments+sizeof(BasicRideLine)*i) BasicRideLine();
        for(unsigned i=0;i<4;++i)new(points+sizeof(Vec2f)*i) Vec2f(0,0);
        auto* buffers=reinterpret_cast<Buffer*>(reinterpret_cast<u8*>(line)+0x138);
        buffers[0]={4,points};
        buffers[1]={3,segments};
        buffers[2]={3,segments+3*sizeof(BasicRideLine)};
    }
};
static LineStorage lines[maxTrees];
static Motion motion[maxTrees];
static ItemModel models[modelSlots][4];
static void fetch(ResourceMgr* mgr) {
    if(relevant(campaign::levelKey()))
        for(auto& spec:meshes)ItemModel::load(mgr,spec.name,spec.path);
}
static void clear() {
    for(auto& tree:models)for(auto& model:tree)model.clear();
    for(auto& state:motion)state={};
}
static void unload(ResourceMgr* mgr) {
    for(auto& spec:meshes)ItemModel::release(mgr,spec.name);
}
static int index(const ActorBase* lift) {
    unsigned data=lift->spriteData2;
    if((data&0xfffffe08u)!=tag || !relevant(campaign::levelKey()))return -1;
    return int((data>>4)&31);
}
static void update(ActorBase* lift,int n) {
    auto* mgr=PlayerMgr::instance();
    auto* p=mgr?mgr->getPlayer():nullptr;
    bool top=false,hip=false;
    if(p && p->layer==lift->layer) {
        float x=p->position.x-lift->position.x-32;
        float y=p->position.y-lift->position.y+drop(x);
        top=x>=-35 && x<=35 && y>=-2 && y<=4 && p->speed.y<=0;
        hip=p->isStatus(PlayerStatus::cHipAttackFall) || p->isStatus(PlayerStatus::cHipAttackLand);
    }
    if(!motion[n].advance(top,hip))return;
    const Vec3f at(lift->position.x+32,lift->position.y,lift->position.z);
    playSfx(SE_PLY_LAND_LEAF,at,false);
#ifdef TWIN_DEBUG
    campaign::trace("palm",unsigned(at.x),unsigned(-at.y),unsigned(n),unsigned(hip));
#endif
}
static void matrix(Mtx34& m,int part,int n,float height) {
    if(part<2) {
        auto* pose=crown[motion[n].frame][part];
        for(int j=0;j<3;++j)for(int k=0;k<4;++k)
            m.rows[j][k]=pose[4*j+k]*(k==3?1.f/256:1.f/4096);
    } else {
        for(int j=0;j<3;++j)for(int k=0;k<4;++k)
            m.rows[j][k]=j==k?1.f:0.f;
        if(part==3)m.rows[1][1]=height*(1.f/96);
    }
}
static bool draw(ActorBase* lift,int n) {
    if(!Renderer::instance())return false;
    // The nearest two trees sharing a slot in the supplied rooms are
    // 1136 pixels apart. Never edit a vertex stream during scene draw.
    auto& set=models[n%modelSlots];
    const float height=16.f*(lift->spriteData2&7);
    const int count=height>0?4:3;
    for(int j=0;j<count;++j) {
        auto& spec=meshes[j];
        if(!set[j].prepare(spec.name,spec.bytes,spec.vertices))return false;
    }
    Mtx34 m;
    auto* mgr=PlayerMgr::instance();
    auto* p=mgr?mgr->getPlayer():nullptr;
    float z=(p?p->position.z:3000.f)-100.f;
    for(int j=count-1;j>=0;--j) {
        matrix(m,j,n,height);
        m.rows[0][3]+=lift->position.x+32;
        m.rows[1][3]+=lift->position.y-64;
        m.rows[2][3]+=z;
        set[j].submit(m);
    }
    return true;
}
} // namespace wii_palms

mw_bl(0x0029c568)
void wiiPalmSetup(LineCollision* line,ActorBase* owner,const LineCollision::Info& info) {
    const int n=wii_palms::index(owner);
    if(n<0) {line->setup(owner,info);return;}
    wii_palms::lines[n].bind(line);
    wii_palms::motion[n]={};
    // The outer lines have angle +/-8192 and length 16/cos(45)+4.
    constexpr float edge=16.f+4.f*.70710678f;
    Vec2f xy[]={{16-edge,-edge},{16,0},{48,0},{48+edge,-edge}};
    auto fixed=info;
    fixed.points=xy;
    line->setup(owner,fixed);
}
