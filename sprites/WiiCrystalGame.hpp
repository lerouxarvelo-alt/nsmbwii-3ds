#pragma once
#include "WiiCrystal.hpp"
#include "WiiCrystalData.hpp"
#include "WiiItem.hpp"
#include "collider/RectCollider.h"

namespace wii_crystals {
using campaign_item::RigidModel;
constexpr unsigned count=sizeof(sites)/sizeof(*sites);
static_assert(count==8 && sizeof(meshes)/sizeof(*meshes)==4,"Unexpected crystal count");

static void fetch(ResourceMgr* mgr) {
    if(campaign::levelKey()==0x0102)
        for(const Mesh& m:meshes)RigidModel::load(mgr,m.key,m.path);
}
static void unload(ResourceMgr* mgr) {
    for(const Mesh& m:meshes)RigidModel::release(mgr,m.key);
}

struct Body {
    alignas(ActorBase) unsigned char base[sizeof(ActorBase)];
    alignas(RectCollider) unsigned char shape[sizeof(RectCollider)];
    ActorBase* owner;
    RectCollider* solid;
    RigidModel model;
    Phase phase;
    Pose pose,previous;
    unsigned controller;

    void clear() {
        if(solid) {
            auto* mgr=ActorBgCollisionMgr::instance();
            if(mgr && mgr->activeListContains(*solid))mgr->removeFromList(*solid);
            solid->RectCollider::~RectCollider();
            owner->ActorBase::~ActorBase();
            owner=nullptr;
            solid=nullptr;
        }
        model.clear();
        phase={};
        controller=0;
    }

    void advance(const Site& site) {
        const int turn=phase.turn();
        if(solid)previous=pose;
        pose.set(site,turn);
        if(!solid)previous=pose;
        const Vec3f point(pose.x,pose.y,-256.f);
        const int rotation=int(unsigned(turn)<<16);
        if(!solid) {
            auto* mgr=ActorBgCollisionMgr::instance();
            if(!mgr)return;
            auto& packet=*reinterpret_cast<ActorBase::CreateInfo* volatile*>(0x005e2cb8);
            auto* saved=packet;
            packet=nullptr;
            owner=::new(base) ActorBase();
            packet=saved;
            owner->position=owner->lastPosition=point;
            owner->layer=0;
            const float w=site.halfWidth,h=site.halfHeight;
            // Gold reads the second pair as the rotation pivot. A nonzero
            // value would swing the collider around one corner of the mesh.
            RectCollider::Info bounds={Vec2f(0,0),Vec2f(0,0),Vec2f(-w,h),Vec2f(w,-h),rotation};
            solid=::new(shape) RectCollider();
            solid->setup(owner,bounds);
            solid->setType(BgCollision::TYPE_SOLID);
            mgr->addToList(*solid);
            return;
        }
        owner->lastPosition=owner->position;
        owner->position=point;
        solid->setAngle(Angle(rotation));
        solid->execute();
    }

    bool visible(const Site& site,const BgScrollMgr* camera) const {
        if(!owner || !camera)return false;
        const float dx=pose.x-camera->screenCenterX,dy=pose.y-camera->screenCenterY;
        const float x=camera->screenWidth*.5f+site.halfWidth+44.f;
        const float y=camera->screenHeight*.5f+site.halfHeight+52.f;
        return dx>-x && dx<x && dy>-y && dy<y;
    }

    // Apply the supplied SRT0 translation to the second GX sample. The
    // prelit primary is I8 * REG0, the per-facet reflection is RGB * REG1.
    // The original hard normals keep the appearance faceted when turning.
    void reflect(const Mesh& mesh,float drift) {
        auto* bytes=model.src;
        auto* vertex=reinterpret_cast<float*>(bytes+0x9e4+
                         reinterpret_cast<const u32*>(bytes)[0x9e4/4]);
        unsigned i=0;
        for(unsigned j=0;j<4;++j) {
            for(;i<mesh.end[j];++i,vertex+=9) {
                const float x=vertex[3],y=vertex[4];
                const float u=.5f+.5f*(pose.c*x-pose.s*y)-drift;
                const float v=.5f-.5f*(pose.s*x+pose.c*y)+drift;
                auto* out=reinterpret_cast<u8*>(vertex+8);
                if(j==1)shade<32>(silver,u,v,gain[j],out);
                else shade<64>(medal,u,v,gain[j],out);
            }
        }
    }

    void draw() {
        Mtx34 matrix;
        matrix.rows[0][0]=pose.c;matrix.rows[0][1]=-pose.s;
        matrix.rows[0][2]=0;matrix.rows[0][3]=pose.x;
        matrix.rows[1][0]=pose.s;matrix.rows[1][1]=pose.c;
        matrix.rows[1][2]=0;matrix.rows[1][3]=pose.y;
        matrix.rows[2][0]=0;matrix.rows[2][1]=0;
        matrix.rows[2][2]=1;matrix.rows[2][3]=-256.f;
        model.submit(matrix);
    }
};

static Body bodies[count];
static unsigned age;
static bool active;

static bool cave() {
    auto* info=StageInfo::instance();
    return campaign::levelKey()==0x0102 && info && info->area==1 && info->zone==0;
}
// Game's simulated blocks, mushrooms and ice balls use course tiles for
// physics. Sample the same moving surfaces the native player sees.
static ice::Tile sample(float x,float y) {
    using ice::Tile;
    if(!active || !cave())return Tile::Air;
    for(unsigned i=0;i<count;++i) {
        const auto& b=bodies[i];
        const auto& h=sites[i];
        if(!b.solid || x<b.pose.x-h.halfWidth-32 || x>b.pose.x+h.halfWidth+32)continue;
        float depth;
        if(b.pose.contains(h,x,y,depth))return depth<4.f?Tile::Slab:Tile::Solid;
    }
    return Tile::Air;
}

template<class World>
static int support(World& w,ice::Block& b,float dy) {
    if(!active || w.layer || !cave())return 0;
    using namespace ice;
    const bool sliding=b.phase==ice::Phase::Sliding;
    const bool fresh=b.phase==ice::Phase::Rest && b.time>=lifetime-1;
    Landing contact{};
    for(unsigned i=0;i<count;++i) {
        const auto& body=bodies[i];
        if(body.solid)
            contact.test(sites[i],body.previous,body.pose,b.body.x,b.body.y,b.body.r-.5f,
                         sliding?b.dx:0.f,dy,fresh);
    }
    if(!contact.found)return 0;
    const float dx=contact.x-b.body.x;
    const float rise=contact.y-b.body.y;
    if(dx && !Sim::wall(w,b.body,dx))b.body.x=contact.x;
    if(rise>0 && Sim::ceiling(w,b.body,rise) && !Sim::ceiling(w,b.body,0.f))return -1;
    if(rise<0 && w.tile(b.body.x,contact.y+.1f)==Tile::Solid)return 0;
    b.body.y=contact.y;
    b.dy=0;
    if(b.crashOnFall && b.dropHeight-contact.y>=23.5f)return -1;
    b.crashOnFall=false;
    if(!sliding)b.phase=ice::Phase::Rest;
    return 1;
}

static bool iceReward(unsigned key,unsigned area,const Vec3f& at) {
    if(key!=0x0102 || area!=1 || !active || !cave())return false;
    const auto& body=bodies[ice.site];
    return body.owner && ice.matches(sites[ice.site],body.pose.c,body.pose.s,at.x,at.y);
}
static void clear() {
    for(auto& b:bodies)b.clear();
    age=0;
    active=false;
}

static void tick(PlayerObject* p) {
    if(!cave()) {
        if(active)clear();
        return;
    }
    active=true;
    ++age;
    for(unsigned i=0;i<count;++i) {
        auto& b=bodies[i];
        const auto& h=sites[i];
        b.advance(h);
#if TWIN_CRYSTAL_TRACE
        if(!(age&15) && b.owner && p->position.x>h.centerX-300 && p->position.x<h.centerX+300)
            campaign::trace("crystal",i+1,b.phase.turn(),int(b.pose.x*10),int(b.pose.y*10));
#endif
    }
    (void)p;
}

static void draw() {
    if(!active || !Renderer::instance() || !cave())return;
    auto* camera=BgScrollMgr::instance();
    unsigned mask=0;
    const float drift=float(age%360)*(1.f/360);
    for(unsigned i=0;i<count;++i) {
        auto& b=bodies[i];
        const auto& site=sites[i];
        if(!b.visible(site,camera))continue;
        const auto& mesh=meshes[site.model];
        if(!b.model.prepare(mesh.key,mesh.bytes,mesh.vertices()))continue;
        const unsigned bit=1u<<site.model;
        if(!(mask&bit)) {
            if(!mask)dynamicgfx::finishDraws();
            mask|=bit;
            b.reflect(mesh,drift);
        }
        b.draw();
    }
}

static void swing(void* state,unsigned* angle,bool held) {
    auto* actor=reinterpret_cast<ActorBase*>(static_cast<u8*>(state)-0x1c8);
    const unsigned id=actor->spriteData1&255;
    if(id<0xc0 || id>=0xc0+count || !cave())return;
    auto& b=bodies[id-0xc0];
    const unsigned owner=actor->getId().getValue();
    if(b.controller!=owner) {
        b.controller=owner;
        b.phase={};
#if TWIN_CRYSTAL_TRACE
        campaign::trace("crystal pivot",id-0xbf,int(actor->position.x),int(actor->position.y),
                        actor->movementId);
#endif
    }
    *angle=b.phase.publish(*angle,held);
    active=true;
}
} // namespace wii_crystals

// USA Gold CenterSwing::onExecute. Preserve its event handling and phase
// accumulator. Only the marked controllers of 1-2 publish the Wii angle
// to their motion groups. This reaches the moving blocks and coins too.
mw_bl(0x00222110)
void wiiCrystalSwing(void* state,unsigned* angle,void* flags) {
    const bool held=static_cast<const u8*>(state)[21]!=0;
    reinterpret_cast<void(*)(void*,unsigned*,void*)>(0x0032e808)(state,angle,flags);
    wii_crystals::swing(state,angle,held);
}
