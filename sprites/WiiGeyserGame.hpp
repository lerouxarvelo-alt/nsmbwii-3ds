#pragma once
#include "WiiItem.hpp"
#include "WiiGeyser.hpp"
#include "WiiGeyserData.hpp"
#if __has_include("WiiAmbientSounds.hpp")
#include "WiiAmbientSounds.hpp"
#endif

namespace wii_geyser {
using campaign_item::ItemModel;
struct Spout {
    Pulse pulse;
    unsigned id;
    bool seen;
};
static Spout columns[64];
static ItemModel models[6];
static bool pending;
static unsigned scrollTime;

static void fetch(ResourceMgr* mgr) {
    if(relevant(campaign::levelKey())) ItemModel::load(mgr,"WiiSand","Item/WiiSand");
}
static void unload(ResourceMgr* mgr) {
    ItemModel::release(mgr,"WiiSand");
}
static void clear() {
    pending=false;
    for(auto& model:models)model.clear();
    for(auto& state:columns)state={};
    scrollTime=0;
}
static void commit() {
    if(!pending)return;
    pending=false;
    for(auto& model:models) {
        if(!model.object || !model.valid(fileSize,count))continue;
        auto* ptr=model.src;
        if(reinterpret_cast<const u32*>(ptr)[0x9e4/4]!=vertexStart-0x9e4)break;
        auto* dst=reinterpret_cast<float*>(ptr+vertexStart);
        // Both submeshes share a 100-tick source SRT0 loop. Scroll the
        // inner column up and the outer layer down on the same mesh.
        const float k=(scrollTime++%100)*.005f;
        for(unsigned i=0;i<count;++i)
            dst[9*i+7]=scroll[i]*(1.f/32768)+(i<48?k:.5f-k);
        break;
    }
}
static Spout* lookup(ActorBase* lift) {
    if((lift->spriteData2&0xfff00000u)!=tag || !relevant(campaign::levelKey()))return nullptr;
    const unsigned index=(lift->spriteData2>>12)&63;
    auto& state=columns[index];
    const unsigned id=lift->getId().getValue();
    if(!state.seen || state.id!=id)state={{},id,true};
    return &state;
}
static float base(const ActorBase* lift) {
    return -float(lift->spriteData2&4095);
}
static PlayerObject* player() {
    auto* mgr=PlayerMgr::instance();
    return mgr?mgr->getPlayer():nullptr;
}
static void apply(PlayerObject* p,const outfit::Contact& c) {
    // Gold's one-way line carries a rider. Entering a jet from the side
    // also pushes the player upward until their feet clear the top.
    if(!relevant(campaign::levelKey()) || c.head || c.blocked || c.swim || c.floor)return;
    auto* mgr=CourseActorMgr::instance();
    if(!mgr)return;
    for(auto& state:columns) {
        if(!state.seen || !state.pulse.pushing())continue;
        auto* lift=mgr->searchById(ActorUniqueID(state.id));
        if(!lift || !lift->isActorActive() || lift->isDeleteRequested() ||
           lift->deleteLater || lift->layer!=p->layer || lookup(lift)!=&state)continue;
        const float x=p->position.x-lift->position.x-32;
        if(x< -30 || x>30 || p->position.y<base(lift)-8 ||
           p->position.y>=lift->position.y-.5f)continue;
        const float speed=p->key.buttonsHeld&PlayerKey::BUTTON_JUMP?5.5f:4.f;
        if(p->speed.y<speed)p->speed.y=speed;
        return;
    }
}
static void update(ActorBase* lift,Spout& state) {
    auto& pulse=state.pulse;
    pulse.advance();
    const float y=base(lift);
    const float h=tipHeight*pulse.height();
    lift->position.y=y+(h>6?h-6:0);
    // The stock line on this lift is re-used for riding, dismount,
    // enemies and transport. Remove it during the gap between jets.
    auto& line=*reinterpret_cast<BgCollision*>(reinterpret_cast<u8*>(lift)+0x1068);
    if(auto* mgr=ActorBgCollisionMgr::instance()) {
        const bool active=mgr->activeListContains(line);
        if(active && !pulse.solid())mgr->removeFromList(line);
        if(!active && pulse.solid())mgr->addToList(line);
    }
    if(pulse.stage==Stage::Sign && pulse.age%12==1)
        spawnEffect(BR_Mr_QsandLandSmoke,Vec3f(lift->position.x+32,y+7,lift->position.z));
    if(pulse.pushing() && pulse.age%8==4) {
        const int spread=(pulse.age*13)%53-26;
        spawnEffect(BR_Mr_QsandLandSmoke_ss_1,
                    Vec3f(lift->position.x+32+spread,lift->position.y+2,lift->position.z));
    }
#ifdef WII_AMBIENT_SOUNDS
    if(auto* p=player()) {
        const float dx=p->position.x-lift->position.x-32;
        const float dy=p->position.y-y;
        if(dx> -235 && dx<235 && dy> -100 && dy<320) {
            const Vec3f sound(lift->position.x+32,lift->position.y,p->position.z);
            if(pulse.stage==Stage::Sign && pulse.age==1)
                playSfx(wii_ambient::SandSign,sound,false);
            if(pulse.pushing())playSfxWhileCalled(wii_ambient::SandSpout,lift->getId(),sound);
        }
    }
#endif
#ifdef TWIN_DEBUG
    if(pulse.age==1)
        campaign::trace("spout",unsigned(lift->position.x),unsigned(-lift->position.y),
                        unsigned(pulse.stage),lift->spriteData2);
#endif
}
static bool draw(ActorBase* lift,const Spout& state) {
    const float h=state.pulse.height();
    if(h<.01f)return true;
    if(!Renderer::instance())return false;
    // Six copies suffice for the visibility range and shortest source
    // spacing of 112px. They share a single immutable mesh allocation.
    const unsigned index=(lift->spriteData2>>12)&63;
    auto& item=models[index%6];
    if(!item.prepare("WiiSand",fileSize,count))return false;
    Mtx34 m;
    // The Gold item has a larger rendered extent than the raw mesh.
    // Fit it to the 64-pixel line and the moving tip at the player's depth.
    for(int i=0;i<3;++i)
        for(int j=0;j<3;++j)m.rows[i][j]=i!=j?0:i==1?h*.84f:.88f;
    m.rows[0][3]=lift->position.x+32;
    m.rows[1][3]=base(lift);
    // The stock metal lift is in a foreground plane. Keep the highest
    // point of the sand behind a rider, even near the edge of the view.
    auto* p=player();
    m.rows[2][3]=(p?p->position.z:lift->position.z)-30;
    item.submit(m);
    pending=true;
    return true;
}
}
