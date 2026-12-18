#pragma once
#include "WiiItem.hpp"
#include "WiiPipeData.hpp"

namespace wii_pipe {
using campaign_item::ItemModel;
constexpr unsigned count=sizeof(pipes)/sizeof(pipes[0]);

struct State {
    Motion motion;
    unsigned id;
    bool seen;
};
static State states[count];
static ItemModel batch[slots][2];

static void fetch(ResourceMgr* mgr) {
    const unsigned level=campaign::levelKey();
    unsigned mask=0;
    for(const auto& pipe:pipes)if(pipe.level==level)mask|=1<<pipe.color;
    for(unsigned hue=0;hue<4;++hue)
        if(mask&(1<<hue))for(auto& piece:models[hue])ItemModel::load(mgr,piece.key,piece.path);
}
static void unload(ResourceMgr* mgr) {
    for(auto& hue:models)for(auto& piece:hue)ItemModel::release(mgr,piece.key);
}
static void clear() {
    for(auto& state:states)state={};
    for(auto& pair:batch)for(auto& item:pair)item.clear();
}
static const Definition* lookup(ActorBase* actor) {
    if((actor->spriteData2&0xfff0)!=marker)return nullptr;
    const unsigned index=actor->spriteData3-1u;
    if(index>=count || campaign::levelKey()!=pipes[index].level)return nullptr;
    return &pipes[index];
}
static State& current(ActorBase* actor,const Definition& pipe) {
    auto& state=states[&pipe-pipes];
    const unsigned id=actor->getId().getValue();
    if(!state.seen || state.id!=id) {
        state.motion.start(pipe);
        state.id=id;
        state.seen=true;
#ifdef TWIN_DEBUG
        campaign::trace("pipe",pipe.x,unsigned(actor->position.x),
                        unsigned(-actor->position.y),actor->spriteData3);
#endif
    }
    return state;
}
static void move(ActorBase* actor,const Definition& pipe) {
    auto& motion=current(actor,pipe).motion;
    motion.advance(pipe);
    actor->position.y=pipe.top(motion.height);
    // ObjPol can defer insertion until its first free-running state.
    // A deactivated collider is possible on late camera spawns.
    auto& body=*reinterpret_cast<RectCollider*>(reinterpret_cast<u8*>(actor)+0x1020);
    if(auto* mgr=ActorBgCollisionMgr::instance()) {
        if(!mgr->activeListContains(body)) {
#ifdef TWIN_DEBUG
            campaign::trace("pipeBg",pipe.x,pipe.anchor,pipe.first,pipe.second);
#endif
            mgr->addToList(body);
        }
    }
}
static bool draw(ActorBase* actor,const Definition& pipe) {
    if(!Renderer::instance())return false;
    auto& pair=batch[slotBases[pipe.color]+pipe.slot];
    for(unsigned i=0;i<2;++i) {
        const auto& part=models[pipe.color][i];
        if(!pair[i].prepare(part.key,part.bytes,part.vertices))return false;
    }
    const float length=current(actor,pipe).motion.height;
    const float sign=pipe.down?-1.f:1.f;
    auto* mgr=PlayerMgr::instance();
    auto* player=mgr?mgr->getPlayer():nullptr;
    const float depth=player?player->position.z:actor->position.z;
    for(unsigned i=0;i<2;++i) {
        Mtx34 m;
        for(unsigned a=0;a<3;++a)for(unsigned b=0;b<3;++b)m.rows[a][b]=0;
        // Roll the complete pipe over for a ceiling mount. Mirroring
        // just the vertical axis would reverse the winding of the mesh.
        // The donor's item matrix has a small local offset at the
        // front of the mesh. Nest the tube under the rim to cover it
        // at full extension, with slightly less depth to avoid z-fight.
        const float joint=15.f-length*.095f;
        m.rows[0][0]=sign*.87f;
        m.rows[1][1]=sign*.87f*(i?(length-joint)/16.f:1.f);
        m.rows[2][2]=i?.855f:.87f;
        m.rows[0][3]=pipe.x+16;
        m.rows[1][3]=pipe.lip(length)-(i?sign*joint:0.f);
        m.rows[2][3]=depth-20.f;
        pair[i].submit(m);
    }
    return true;
}
}

// Gold ObjPol::onExecute updates its rectangle just after this state
// dispatch. Stock sprites keep both their normal dispatch and renderer.
mw_bl(0x003dda50)
void wiiPipeMove(void* machine) {
    auto* actor=reinterpret_cast<ActorBase*>(static_cast<u8*>(machine)-0xfd8);
    if(auto* pipe=wii_pipe::lookup(actor))wii_pipe::move(actor,*pipe);
    else reinterpret_cast<void(*)(void*)>(0x001387b0)(machine);
}
