#pragma once
#include "WiiItem.hpp"
#include "WiiFlying.hpp"
#include "WiiFlyingData.hpp"

namespace wii_flying {
using campaign_item::ItemModel;
constexpr unsigned beetleCount=sizeof(beetles)/sizeof(beetles[0]);
constexpr unsigned rayCount=sizeof(rays)/sizeof(rays[0]);
static_assert(beetleCount==72 && rayCount==26,"Unexpected Wii route count");

struct Flight {
    unsigned actor;
    bool live,hidden;
    Ride ride;
};
struct Batch {
    ItemModel models[14];
    unsigned count;
    void clear() {
        for(auto& model:models)model.clear();
        count=0;
    }

    // A species shares its animated mesh across all visible lift instances.
    // Wait on the preceding frame only once. Interpolate the source CHR0
    // transforms and rewrite position/normal attributes in linear memory.
    void update(const Mesh& mesh,unsigned ticks) {
        if(!count)return;
        count=0;
        auto& model=models[0];
        if(!model.object || !model.valid(mesh.size,mesh.count) ||
           reinterpret_cast<const u32*>(model.src)[0x9e4/4]!=mesh.vertex-0x9e4 ||
           mesh.bones>41)return;
        auto* points=reinterpret_cast<const short*>(model.src+mesh.rest);
        auto* frames=reinterpret_cast<const short*>(model.src+mesh.transforms);
        auto* vertex=reinterpret_cast<float*>(model.src+mesh.vertex);
        float palette[41][12];
        const unsigned phase=ticks%mesh.duration;
        const unsigned next=phase+1==mesh.duration?0:phase+1;
        const short* a=frames+(phase/2)*mesh.bones*12;
        const short* b=frames+(next/2)*mesh.bones*12;
        for(unsigned j=0;j<mesh.bones;++j)
            for(int k=0;k<12;++k)
                palette[j][k]=(*a++ + *b++)*((k&3)==3 ? 1.f/256 : 1.f/8192);
        for(unsigned i=0;i<mesh.count;++i,points+=7,vertex+=9) {
            const auto joint=unsigned(points[6]);
            if(joint>=mesh.bones)continue;
            const auto* mat=palette[joint];
            for(int k=0;k<3;++k,mat+=4) {
                vertex[k]=(mat[0]*points[0]+mat[1]*points[1]+mat[2]*points[2])*(1.f/128)+mat[3];
                vertex[k+3]=(mat[0]*points[3]+mat[1]*points[4]+mat[2]*points[5])*(1.f/16384);
            }
        }
    }
};
static Batch batch[3];
static Flight flights[beetleCount];
static unsigned ticks;
static Chain chain;
static int rayClocks[16];
static void advanceWaves() {
    const auto* camera=BgScrollMgr::instance();
    if(!camera)return;
    for(const auto& marker:rays) {
        if(marker.kind!=Gate)continue;
        const int period=(marker.flags>>8)&0xff0;
        auto& age=rayClocks[marker.group()];
        // The first wave already crosses the starting bank. Later
        // markers enter the Wii load margin as the camera moves right.
        // Gate by position so a midway restart keeps its correct waves.
        if(!ticks)age=-1;
        if(age<0 && marker.group()!=8 && camera->screenCenterX+608.f<marker.x)continue;
        if(++age>=period)age=0;
    }
}
static bool pending;

static bool relevant(unsigned key) {return key==wingKey || key==rayKey;}
static void fetch(ResourceMgr* mgr) {
    const auto key=campaign::levelKey();
    if(!relevant(key))return;
    for(unsigned i=0;i<3;++i)
        if((i==Ray)==(key==rayKey))ItemModel::load(mgr,assets[i].key,assets[i].path);
}
static void unload(ResourceMgr* mgr) {
    for(const auto& mesh:assets)ItemModel::release(mgr,mesh.key);
}
static void clear() {
    ticks=0;
    chain={};
    pending=false;
    for(auto& f:flights)f={};
    for(auto& b:batch)b.clear();
}
static void commit() {
    if(!pending)return;
    pending=false;
    for(unsigned i=0;i<3;++i)batch[i].update(assets[i],ticks);
}
static void tick(PlayerObject* player) {
    if(!relevant(campaign::levelKey()))return;
    if(campaign::levelKey()==rayKey)advanceWaves();
    ++ticks;
    if(chain.count && player->isNowBgCross(BgCross::cFoot)) {
        auto* line=player->bgCollisionCheck.getCollisionOwnerFoot();
        auto* actor=line?line->getOwner():nullptr;
        if(!actor || (actor->spriteData2&0xffff0000u)!=tag)chain={};
    }
#ifdef TWIN_DEBUG
    if((ticks&63)==1) {
        auto* c=BgScrollMgr::instance();
        if(c)campaign::trace("flight",ticks,int(player->position.x),int(-player->position.y),
            (unsigned(c->screenCenterX)<<16)|unsigned(-c->screenCenterY));
    }
#endif
}
static const Route* route(ActorBase* actor,Flight*& f) {
    if((actor->spriteData2&0xffff0000)!=tag)return nullptr;
    const unsigned index=actor->spriteData2&0xffff;
    const unsigned key=campaign::levelKey();
    if(!relevant(key) || index>=(key==wingKey?beetleCount:rayCount))return nullptr;
    f=flights+index;
    const auto id=actor->getId().getValue();
    if(!f->live || f->actor!=id)*f={id,true,false,{}};
    return (key==wingKey?beetles:rays)+index;
}

static PlayerObject* player() {
    auto* mgr=PlayerMgr::instance();
    return mgr?mgr->getPlayer():nullptr;
}

// Wii daEnPataMet 0xe0924 counts distinct carriers and releases a
// 1-Up above the player on landing eight. Let Gold own the mushroom.
static void reward(PlayerObject* p,const Route& path) {
    if(!chain.land(unsigned(&path-beetles)))return;
    p->playStreakSfx((chain.count-1)%8,false);
    if(!chain.reward())return;
    auto* items=ItemMgr::instance();
    auto* camera=BgScrollMgr::instance();
    if(!items || !camera)return;
    const Vec3f above(p->position.x,camera->screenCenterY+91.f,p->position.z);
    constexpr auto drop=ItemBase::SpawnBehavior::cNormal;
    auto* bonus=items->createItem(above,s64(unsigned(drop))<<24,ItemType::c1UpKinoko);
    if(bonus)spawnEffect(BR_Mr_LandSmokeStar_2,above);
#ifdef TWIN_DEBUG
    campaign::trace("flock-up",ticks,chain.count,bonus!=nullptr);
#endif
}

static void update(ActorBase* lift,Flight& f,const Route& path) {
    auto* data=reinterpret_cast<u8*>(lift);
    auto& line=*reinterpret_cast<BgCollision*>(data+0x1068);
    // Horizontal lifts copy this cached origin and offset to position
    // just before advancing their original one-way collision line.
    auto& base=*reinterpret_cast<Vec3f*>(data+0x1234);
    auto& dx=*reinterpret_cast<float*>(data+0x124c);
    dx=0;
    auto* p=player();
    if(path.kind==Wing || path.kind==Heavy) {
        const bool riding=p && p->isNowBgCross(BgCross::cFoot) &&
            p->bgCollisionCheck.getCollisionOwnerFoot()==&line;
        const bool landing=riding && !f.ride.occupied;
        if(landing)reward(p,path);
        f.ride.step(path.kind==Heavy,riding,riding && p->isStatus(PlayerStatus::cHipAttackLand));
        base.x=path.center(ticks)-path.halfWidth();
        // Gold's cull box is normally 832px wide. Projected actors start
        // farther right as the flock approaches at up to 1.5x the camera
        // speed. Keep incoming shells alive, release them as usual behind.
        const auto* camera=BgScrollMgr::instance();
        lift->existDistance.x=camera && base.x>camera->screenCenterX+320.f ? 2688.f : 832.f;
        lift->visibleAreaOffset.y=0;
        // The 3DS viewport is shorter than the Wii camera. Keep enough
        // headroom to dismount if a small carrier reaches the top of 7-6.
        if(path.home()+f.ride.offset> -356.f)f.ride.offset=-356.f-path.home();
        base.y=path.home()+f.ride.offset;
#ifdef TWIN_DEBUG
        if(landing || ((ticks&255)==1 && p && ice::absval(base.x-p->position.x)<270))
            campaign::trace(landing?"board":"flock",ticks,lift->spriteData2,
                            int(base.x),int(-base.y));
#endif
    } else {
        Arc arc{};
        if(path.kind==Ray) {
            arc.sample(path,rayClocks[path.group()],480.f);
            base.x=arc.x-path.halfWidth();
            base.y=arc.y+22;
#ifdef TWIN_DEBUG
            if(arc.visible && (ticks&127)==1 && p && ice::absval(arc.x-p->position.x)<225)
                campaign::trace("ray",ticks,lift->spriteData2,int(arc.x),int(-base.y));
#endif
        }
        f.hidden=!arc.visible;
        if(auto* mgr=ActorBgCollisionMgr::instance()) {
            const bool active=mgr->activeListContains(line);
            if(active && f.hidden)mgr->removeFromList(line);
            if(!active && !f.hidden)mgr->addToList(line);
        }
    }
}

static bool draw(ActorBase* lift,Flight& f,const Route& path) {
    if(f.hidden || path.kind==Gate)return true;
    auto* p=player();
    if(!Renderer::instance())return false;
    auto& b=batch[path.kind];
    const auto& mesh=assets[path.kind];
    auto* c=BgScrollMgr::instance();
    const float x=lift->position.x+path.halfWidth();
    const float y=lift->position.y;
    if(c && (ice::absval(x-c->screenCenterX)>320 || ice::absval(y-c->screenCenterY)>230))
        return true;
    if(b.count>=sizeof(b.models)/sizeof(b.models[0]))return false;
    auto& model=b.models[b.count];
    if(!model.prepare(mesh.key,mesh.size,mesh.count))return false;
    ++b.count;
    const float scale=path.kind==Wing?1.5f:1.f;
    const float height=path.kind==Wing?6.f:path.kind==Heavy?29.f:15.f;
    const float press=f.ride.impact*(path.kind==Heavy?.011f:.016f);
    const float vertical=scale*(1.f-press);
    const float sn=path.direction()*(path.kind==Ray?.9396926f:.8660254f);
    const float cs=path.kind==Ray?.3420201f:.5f;
    Mtx34 m;
    m.rows[0][0]=cs*scale;m.rows[0][1]=0;m.rows[0][2]=sn*scale;m.rows[0][3]=x;
    m.rows[1][0]=0;m.rows[1][1]=vertical;m.rows[1][2]=0;m.rows[1][3]=y-height*(1.f-press);
    m.rows[2][0]=-sn*scale;m.rows[2][1]=0;m.rows[2][2]=cs*scale;
    // Keep the closest wingtip behind the avatar even when two
    // intersecting flights pass over a static platform.
    const float depth=path.kind==Ray?126.f:path.kind==Heavy?64.f:30.f;
    m.rows[2][3]=(p?p->position.z:lift->position.z)-depth;
    model.submit(m);
    pending=true;
    return true;
}
}

// LiftRideHmove. Stock courses and ordinary platforms retain both calls.
mw_bl(0x0029bde4)
void wiiFlyingMove(void* machine) {
    auto* lift=reinterpret_cast<ActorBase*>(static_cast<u8*>(machine)-0xfd8);
    wii_flying::Flight* flight;
    if(auto* path=wii_flying::route(lift,flight))wii_flying::update(lift,*flight,*path);
    else reinterpret_cast<void(*)(void*)>(0x001387b0)(machine);
}

mw_bl(0x0029ba94)
void wiiFlyingDraw(void* renderer) {
    auto* lift=reinterpret_cast<ActorBase*>(static_cast<u8*>(renderer)-0xfec);
    wii_flying::Flight* flight;
    auto* path=wii_flying::route(lift,flight);
    if(!path || !wii_flying::draw(lift,*flight,*path))
        reinterpret_cast<void(*)(void*)>(0x0033cd0c)(renderer);
}
