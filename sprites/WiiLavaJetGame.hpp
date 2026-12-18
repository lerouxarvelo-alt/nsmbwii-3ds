#pragma once
#include "WiiItem.hpp"
#include "WiiLavaJetData.hpp"

namespace wii_lava {
using campaign_item::ItemModel;
constexpr unsigned jetCount=sizeof(jets)/sizeof(jets[0]);
static_assert(jetCount==74,"Unexpected lava-jet count");
static Motion states[jetCount];
static ItemModel batch[10];
static bool pending,active;
static unsigned animation;

static void fetch(ResourceMgr* mgr) {
    if(relevant(campaign::levelKey()))ItemModel::load(mgr,"WiiLavaJet","Item/WiiLavaJet");
}
static void unload(ResourceMgr* mgr) {
    ItemModel::release(mgr,"WiiLavaJet");
}
static void clear() {
    pending=active=false;
    animation=0;
    for(auto& model:batch)model.clear();
    for(auto& state:states)state={};
}

static void tick(PlayerObject* p,const outfit::Contact& c) {
    const unsigned level=campaign::levelKey();
    if(!relevant(level))return;
    auto* room=StageInfo::instance();
    if(!room)return;
    active=true;
    animation=(animation+1)%300;
    for(unsigned i=0;i<jetCount;++i) {
        const auto& jet=jets[i];
        auto& state=states[i];
        const float dx=p->position.x-jet.x;
        if(!jet.matches(level,room->area,room->zone) || dx< -338 || dx>338) {
            state={};
            continue;
        }
        const auto was=state.phase;
        state.advance(jet);
        if(dx< -252 || dx>252)continue;
        const Vec3f base(jet.x,-float(jet.y)+9,p->position.z);
        if(was!=state.phase) {
            if(state.phase==Phase::Wake || state.phase==Phase::Rise) {
                spawnEffect(BR_Cm_MagmaSplash,base);
                playSfx(SE_O_COMMON_SPLASH_LAVA,base,false);
            }
#ifdef TWIN_DEBUG
            campaign::trace("lava",jet.x,unsigned(state.phase),unsigned(state.scale*1000),
                            unsigned(p->position.x));
#endif
        }
        if(c.blocked || p->starTimer || p->invulnTimer)continue;
        if(state.contact(dx,p->position.y+jet.y,crest)) {
#ifdef TWIN_DEBUG
            campaign::trace("lavahit",jet.x,unsigned(-p->position.y),unsigned(state.scale*1000),
                            unsigned(p->position.x));
#endif
            // A geyser burns the player. Gold's cLava would kill even
            // a powered-up player, which is reserved for the lava pool.
            p->setDamage(nullptr,DamageType::cFire);
            break;
        }
    }
}

static void draw(bool playing,float depth) {
    if(!playing || !active || !Renderer::instance())return;
    unsigned used=0;
    for(unsigned i=0;i<jetCount;++i) {
        const auto& state=states[i];
        if(state.scale<.01f || used>=sizeof(batch)/sizeof(*batch))continue;
        auto& model=batch[used++];
        if(!model.prepare("WiiLavaJet",size,count))continue;
        Mtx34 m;
        for(unsigned a=0;a<3;++a)
            for(unsigned b=0;b<3;++b)
                m.rows[a][b]=a==b?(a==1?state.scale*projectionY:projectionX):0.f;
        m.rows[0][3]=jets[i].x;
        m.rows[1][3]=-float(jets[i].y);
        m.rows[2][3]=depth-34.f;
        model.submit(m);
        pending=true;
    }
}
static void commit() {
    if(!pending)return;
    pending=false;
    auto& model=batch[0];
    if(!model.object || !model.valid(size,count) ||
       reinterpret_cast<const u32*>(model.src)[0x9e4/4]!=start-0x9e4)return;
    auto* dst=reinterpret_cast<float*>(model.src+start);
    const float k=animation*(1.f/300);
    for(unsigned i=0;i<count;++i) {
        dst[9*i+6]=scroll[2*i]*(1.f/8192)+k;
        dst[9*i+7]=scroll[2*i+1]*(1.f/8192)+2*k;
    }
}
}
