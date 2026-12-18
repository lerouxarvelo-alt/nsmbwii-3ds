#pragma once
#if TWIN_FLOES
#include "WiiFloe.hpp"
#endif
#include "WiiItem.hpp"
#if __has_include("WiiAmbientSounds.hpp")
#include "WiiAmbientSounds.hpp"
#endif
#include "WiiIcicleData.hpp"
#include "WiiIcicleBody.hpp"
#include "WiiIcicleFX.hpp"
#if TWIN_ICE_SNAKE
#include "WiiIceSnakeGame.hpp"
#endif

namespace wii_icicle {
using campaign_item::ItemModel;
constexpr unsigned count=sizeof(points)/sizeof(*points);
static_assert(count==211,"Expected the 3-3 and 3-castle icicles");
static_assert(sizeof(poses)/sizeof(*poses)==189,"Expected all six motion tracks");
static Motion states[count];
// One immutable resource per mesh. A different transform is submitted
// for every visible instance, including the dense lower cave in 3-3.
static ItemModel models[17+11+20+19+6+6];
constexpr unsigned first[]={0,17,28,48,67,73,79};
static unsigned timer;

static bool level(unsigned key) {return key==0x0303 || key==0x0318;}
static void fetch(ResourceMgr* mgr) {
    auto key=campaign::levelKey();
    if(!level(key))return;
    for(unsigned i=key==0x0318?4:0;i<6;++i)
        ItemModel::load(mgr,meshes[i].name,meshes[i].path);
}
static void clear() {
    for(auto& body:bodies)body.clear();
    fx.clear();
    for(auto& m:models)m.clear();
    for(auto& s:states)s={};
    timer=0;
}
static void unload(ResourceMgr* mgr) {
    for(const auto& m:meshes)ItemModel::release(mgr,m.name);
}

static bool ground(float x,float depth) {
    auto tile=game.tile(x,-depth);
    if(tile==ice::Tile::Solid || tile==ice::Tile::Slab)return true;
    if(tile==ice::Tile::Platform && (unsigned(depth)&15)<5)return true;
    for(const auto& block:sim.blocks)
        if(block.solid() && ice::absval(x-block.body.x)<block.body.r &&
           -depth<=block.body.top() && -depth>block.body.top()-6)return true;
    return false;
}

// Resolve live landing surfaces, including the moving platform detector.
// The manager's lists are read only and no native pointer escapes this tick.
struct Surfaces {
    struct Top {float x,y,half;};
    Top tops[48];
    unsigned count;
    float tail;
    void read(unsigned key) {
#if TWIN_FLOES
        if(key==0x0303)wii_floe::decks([&](float x,float y,float,float,float half,unsigned){
            if(count<48)tops[count++]={x,y,half};
        });
#endif
#if TWIN_ICE_SNAKE
        if(key==0x0318){wii_snake::read(*this);return;}
#endif
        auto* mgr=ActorBgCollisionMgr::instance();
        if(!mgr)return;
        auto* list=reinterpret_cast<ActorBgCollisionMgr::CollisionList*>(
                      reinterpret_cast<u8*>(mgr)+0x10);
        unsigned seen=0;
        for(auto* n=list->front();n && ++seen<512;n=n->next) {
            auto* c=n->obj;
            if(!c || c->isInactive() || !c->getFollowArg().positionPtr)continue;
            auto* actor=c->getOwner();
            if(!actor)continue;
            bool snake=actor->profileId==ProfileId::SnakeBlock ||
                       actor->profileId==ProfileId::SnakeBlockSync;
            if(!snake && actor->profileId!=ProfileId::LiftRail)continue;
            float half=snake?8.f:float(((actor->spriteData1&15)+2)*8);
            const float x=c->getPosX(),y=-c->getPosY()-(snake?8.f:0.f);
            // daEnSnakeBlock_c::create uses +1788 as the rear guide
            // and +1952 as its world X on the monotone castle route.
            if(snake && (!tail || x<tail))tail=x;
            if(count<48)tops[count++]={x,y,half};
        }
        (void)key;
    }
    bool land(float x,float& tip,float travel) const {
        for(unsigned i=0;i<count;++i) {
            const auto& t=tops[i];
            if(ice::absval(x-t.x)<=t.half+1 && tip>=t.y-1 && tip<=t.y+travel+2) {
                tip=t.y;return true;
            }
        }
        return false;
    }
};

static void tick(PlayerObject* player,const ice::Player& input,const outfit::Contact& contact) {
    unsigned key=campaign::levelKey();
    if(!level(key))return;
    auto* room=StageInfo::instance();
    if(!room || !player)return;
    ++timer;
    Surfaces surfaces;
    surfaces.count=0;surfaces.tail=0;
    if((key==0x0318 && !room->area && room->zone==1) ||
       (key==0x0303 && room->area==1))surfaces.read(key);
    for(auto& body:bodies)body.current=false;
    fx.tick();
    auto* camera=BgScrollMgr::instance();
    const auto& b=input.body;
    float center=camera?camera->screenCenterX:b.x;
    float half=camera?camera->screenWidth*.5f:200;
    bool immune=contact.blocked || player->starTimer || player->invulnTimer ||
                player->powerup==Powerup::cMega;
    bool cracked=false;
#ifdef WII_AMBIENT_SOUNDS
    unsigned warning=0;
#endif
    for(unsigned i=0;i<count;++i) {
        const auto& p=points[i];
        auto& state=states[i];
        if(!p.matches(key,room->area,room->zone)){state={};continue;}
        const float x=p.x;
        if(ice::absval(center-x)>half+(p.giant()?192:64)) {
            if(!p.giant())state={};
            continue;
        }
        const auto was=state.phase;
        float trigger=p.rail() && surfaces.tail>0?surfaces.tail:b.x;
        state.advance(p,trigger-x);
        const float depth=p.y+state.offset;
        const Vec3f pos(x,-depth-float(p.sensor()),player->position.z);
        bool hurt=!immune && state.contact(p,b.x-x,-b.y-depth,b.r,b.h);
        if(state.phase==Phase::Falling) {
            float tip=depth+p.sensor();
            bool hit=ground(x,tip);
            if(!hit && surfaces.land(x,tip,state.velocity))hit=true;
            if(!hit && tip>=p.y+384)state.set(Phase::Gone);
            if(hit) {
                for(unsigned back=0;back<4 && ground(x,tip-1);++back) {
                    --tip;
                }
                state.offset=tip-p.sensor()-p.y;
                state.impact(p);
                if(!cracked) {
#ifdef WII_AMBIENT_SOUNDS
                    playSfx(p.giant()?wii_ambient::IcicleBigLand:wii_ambient::IcicleBreak,pos,false);
#endif
                    cracked=true;
                }
                fx.impact(x,-tip+(p.giant()?0.f:p.length()*.33f),p.giant());
            } else if(auto* water=TileMgr::instance) {
                if(water->liquidType==TileMgr::LIQUID_TYPE_WATER &&
                   depth>=-water->liquidLevel && depth-state.velocity< -water->liquidLevel)
                    spawnEffect(BR_Mr_LandWaterBubble_ss_1,Vec3f(x,water->liquidLevel,pos.z));
            }
        } else if(state.phase==Phase::Landed) {
            float tip=depth+p.sensor();
            if(!ground(x,tip) && !surfaces.land(x,tip,0) && (p.data>>16)!=2)
                state.set(Phase::Loose);
        }
        if(p.giant() && state.phase!=Phase::Gone && state.phase!=Phase::Loose)
            collide(p,state,pos.z,player->layer);
        if(hurt) {
            player->setDamage(nullptr,DamageType::cNormal);
            immune=true;
#ifdef TWIN_DEBUG
            campaign::trace("icicle-hit",p.x,unsigned(depth),unsigned(b.x),unsigned(-b.y));
#endif
        }
#ifdef WII_AMBIENT_SOUNDS
        // 7eda0 and 127f0 use a held emitter. The shared warning
        // score loops until the final shake, then the handle expires.
        if(state.phase==Phase::Tremor && !(warning&(1u<<unsigned(p.giant())))) {
            playSfxWhileCalled(p.giant()?wii_ambient::IcicleBigSign:wii_ambient::IcicleSign,
                               player->getId(),pos);
            warning|=1u<<unsigned(p.giant());
        }
#endif
        if(was!=state.phase) {
#ifdef TWIN_DEBUG
            campaign::trace("icicle",p.x,unsigned(state.phase),unsigned(depth),timer);
#endif
        }
    }
    for(auto& body:bodies)if(!body.current)body.clear();
#ifdef TWIN_DEBUG
    if(!(timer%90))campaign::trace("icicle-watch",unsigned(surfaces.tail),surfaces.count,
                                    unsigned(b.x),unsigned(half));
#endif
}

static void draw(bool playing,float z) {
    unsigned key=campaign::levelKey();
    if(!playing || !timer || !level(key) || !Renderer::instance())return;
    auto* room=StageInfo::instance();
    auto* cam=BgScrollMgr::instance();
    if(!room || !cam)return;
    fx.begin();
    unsigned used[6]={};
    for(unsigned i=0;i<count;++i) {
        const auto& p=points[i];
        const auto& state=states[i];
        if(!p.matches(key,room->area,room->zone) || state.phase==Phase::Gone)continue;
        if(ice::absval(p.x-cam->screenCenterX)>cam->screenWidth*.5f+(p.giant()?46:22))continue;
        const float py=-float(p.y)-state.offset;
        if(py<cam->screenBottom-16 || py-p.length()>cam->screenTop+16)continue;
        unsigned mesh=(p.giant() && state.phase==Phase::Landed)?5:p.mesh;
        unsigned j=first[mesh]+used[mesh]++;
        if(j>=first[mesh+1])continue;
        auto& model=models[j];
        const auto& m=meshes[mesh];
        if(!model.prepare(m.name,m.size,m.count))continue;
        Mtx34 matrix;
        for(unsigned a=0;a<3;++a)for(unsigned b=0;b<4;++b)
            matrix.rows[a][b]=p.fixed()?(a==b?1.f:0.f):
              poses[state.pose(p)][a*4+b]*(b==3?1.f/256:1.f/4096);
        if(p.giant())rotate(matrix,state.turn);
        matrix.rows[0][3]+=float(p.x)+state.shake();
        matrix.rows[1][3]+=py;
        matrix.rows[2][3]+=z-12;
        model.submit(matrix,state.scale()*.84f);
        if(!p.fixed() && (state.phase==Phase::Idle || state.phase==Phase::Tremor))
            fx.drip(timer,p.x,py-p.length(),z,p.giant()?1.35f:1.f);
    }
    fx.finish(z);
}
} // namespace wii_icicle
