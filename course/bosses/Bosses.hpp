#pragma once
#include "WiiItem.hpp"
#include "Core.hpp"
#include "BossAssets.hpp"

namespace exclusive {
using campaign_item::ItemModel;
namespace artdata=boss_assets;
struct ResourceSpec {const char* key;const char* path;unsigned bytes,count,start;};
#define TWIN_BOSS_SPEC(Part) static constexpr ResourceSpec Part = { \
    "TwinBoss" #Part,"Item/TwinBoss" #Part,artdata::Part::size,artdata::Part::count,artdata::Part::start }
TWIN_BOSS_SPEC(Mage);
TWIN_BOSS_SPEC(Junior);
TWIN_BOSS_SPEC(Car);
TWIN_BOSS_SPEC(Hull);
TWIN_BOSS_SPEC(Ball);
TWIN_BOSS_SPEC(Block);
#undef TWIN_BOSS_SPEC

// Gold's projectile and wand emitters loop. Move one set per shot and
// explicitly retire it on impact or warp, even if a fight is interrupted.
struct Particle {
    alignas(Effect) u8 storage[sizeof(Effect)];
    Effect* fx;
    PtclMgr* owner;
    void stop() {
        if(fx && owner && owner==PtclMgr::instance() && fx->isAlive())fx->kill();
        fx=nullptr;owner=nullptr;
    }
    void follow(u32 id,Point p,float z,float size) {
        auto* mgr=PtclMgr::instance();
        if(!mgr || mgr!=owner)stop();
        if(!mgr)return;
        Vec3f q(p.x,p.y-floorDepth,z+7),scale(size,size,size);
        if(!fx || !fx->isAlive()){
            owner=mgr;
            fx=new(storage)Effect();
            if(!fx->createEffect(id,&q,nullptr,&scale))stop();
        }else if(!fx->update(&q,nullptr,&scale))stop();
    }
};

struct Battle {
    State game;
    ItemModel body,carrier,ride,ball,blocks[slabCount];
    unsigned ids[3];
    unsigned slot;
    bool pending;
    Particle charge,shot,tail;
};
static Battle battle;

static Fight room() {
    auto kind=fromKey(campaign::levelKey());
    if(kind==Fight::None)return kind;
    auto* s=StageInfo::instance();
    if(!s || s->area!=1)return Fight::None;
    // A fallback archive can still contain a native Reznor battle in area 2.
    // Only the new rooms have this full-screen location and exact geometry.
    auto* data=CourseData::instance();
    auto* file=data?data->getFile(1):nullptr;
    if(!file || !file->locatons || file->locatonsCount!=1)return Fight::None;
    auto& r=file->locatons[0];
    if(r.id!=240+unsigned(kind) || r.x!=64 || r.y!=320 ||
       r.width!=320 || r.height!=192)return Fight::None;
    return kind;
}
static void load(ResourceMgr* mgr) {
    auto kind=room();
    if(!mgr || kind==Fight::None)return;
    auto open=[&](const ResourceSpec& f){ItemModel::load(mgr,f.key,f.path);};
    if(kind==Fight::Mage){open(Mage);open(Block);}
    else {
        open(Junior);
        if(kind==Fight::Bomb){open(Hull);open(Ball);}
        else open(Car);
    }
    campaign::trace("boss resources",campaign::levelKey(),unsigned(kind));
}
static void unload(ResourceMgr* mgr) {
    const ResourceSpec* files[]={&Mage,&Junior,&Car,&Hull,&Ball,&Block};
    for(auto* f:files)ItemModel::release(mgr,f->key);
}
static void clear() {
    battle.pending=false;
    battle.charge.stop();battle.shot.stop();battle.tail.stop();
    battle.body.clear();battle.carrier.clear();battle.ride.clear();battle.ball.clear();
    for(auto& m:battle.blocks)m.clear();
    for(auto& id:battle.ids)id=0;
    battle.game={};battle.slot=0;
}
static bool prepare(ItemModel& m,const ResourceSpec& f) {
    return m.prepare(f.key,f.bytes,f.count);
}
static bool setup(Fight kind) {
    // The course-form loader can run before StageInfo commits a pipe warp.
    // Defer those few loads until the matching location is current.
    load(ResourceMgr::instance);
    if(kind==Fight::Mage){
        if(!prepare(battle.body,Mage))return false;
        for(auto& model:battle.blocks)if(!prepare(model,Block))return false;
    }else{
        if(!prepare(battle.body,Junior))return false;
        if(!prepare(battle.carrier,kind==Fight::Bomb?Hull:Car))return false;
        if(kind==Fight::Duel && !prepare(battle.ride,Car))return false;
        if(kind==Fight::Bomb && !prepare(battle.ball,Ball))return false;
    }
    battle.game.start(kind);
    return true;
}

static void present(ItemModel& model,Point p,float z,float scale,float face=0) {
    Mtx34 m;
    const float sn=face*.819152f,cs=face?.573576f:1.f;
    m.rows[0][0]=cs;m.rows[0][1]=0;m.rows[0][2]=sn;m.rows[0][3]=p.x;
    m.rows[1][0]=0;m.rows[1][1]=1;m.rows[1][2]=0;m.rows[1][3]=p.y-floorDepth;
    m.rows[2][0]=-sn;m.rows[2][1]=0;m.rows[2][2]=cs;m.rows[2][3]=z;
    model.submit(m,scale);
}
static void draw(float z) {
    auto& g=battle.game;
    if(g.kind==Fight::None || g.kind!=room() || g.done)return;
    if(g.kind==Fight::Mage){
        for(unsigned i=0;i<slabCount;++i){
            Point p=g.platform(i);
            if(g.vanish[i]||p.x<62||p.x>386)continue;
            p.y-=12;
            present(battle.blocks[i],p,z-26,.76f);
        }
    }else if(g.kind==Fight::Duel && !g.defeat){
        present(battle.ride,g.driver,z+9,1.f);
    }else if(g.kind==Fight::Bomb && g.timer){
        present(battle.ball,g.bomb,z+5,g.timer>310 && (g.age&4)?.52f:.46f);
    }
    if(!g.visible())return;
    const float k=g.showScale();
    Point p=g.boss;
    if(g.kind==Fight::Mage)present(battle.body,p,z-1,k*.79f,g.facing);
    else {
        const bool big=g.kind==Fight::Bomb;
        present(battle.carrier,p,z+5,k*(big?.94f:1.05f));
        p.y+=big?19:3;
        present(battle.body,p,z-3,k*(big?1.04f:.89f),g.facing);
    }
    battle.pending=true;
}

// Motion tracks are sampled from the supplied rig every four source frames.
// Blend each bone once, then apply its pose to the bound vertices in FCRAM.
template<unsigned Joints,unsigned Count,unsigned Tracks>
static void skin(const ResourceSpec& file,const artdata::Vertex (&mesh)[Count],
                 const artdata::Clip (&tracks)[Tracks],const short (*poses)[12]) {
    auto& m=battle.body;
    auto& g=battle.game;
    if(!m.object || !m.valid(file.bytes,Count) || g.pose>=Tracks ||
       reinterpret_cast<const u32*>(m.src)[0x9e4/4]!=file.start-0x9e4)return;
    const auto& c=tracks[g.pose];
    unsigned phase=(g.time%c.ticks)*c.steps;
    unsigned first=(c.start+phase/c.ticks)*Joints;
    float k=float(phase%c.ticks)/c.ticks;
    float matrix[Joints][12];
    for(unsigned j=0;j<Joints;++j)for(int i=0;i<12;++i) {
        float a=poses[first+j][i],b=poses[first+j+Joints][i];
        matrix[j][i]=(a+(b-a)*k)*((i&3)==3?1.f/256:1.f/4096);
    }
    dynamicgfx::finishDraws();
    float* out=reinterpret_cast<float*>(m.src+file.start);
    for(const auto& v:mesh) {
        const auto* bone=matrix[v.bone];
        for(int i=0;i<3;++i) {
            const auto* r=bone+4*i;
            out[i]=(r[0]*v.p[0]+r[1]*v.p[1]+r[2]*v.p[2])*(1.f/256)+r[3];
            out[i+3]=(r[0]*v.n[0]+r[1]*v.n[1]+r[2]*v.n[2])*(1.f/127);
        }
        out+=9;
    }
}
static void commit() {
    if(!battle.pending)return;
    battle.pending=false;
    if(battle.game.kind==Fight::Mage){
        namespace a=artdata::Mage;
        skin<a::joints>(Mage,a::mesh,a::motions,a::poses);
    }else{
        namespace a=artdata::Junior;
        skin<a::joints>(Junior,a::mesh,a::motions,a::poses);
    }
}
static void summon(unsigned index,const Vec3f& pos,PlayerObject* p) {
    auto* mgr=CourseActorMgr::instance();
    if(!mgr)return;
    static constexpr unsigned profiles[]={ProfileId::Kuribo,ProfileId::Nokonoko,
                                          ProfileId::Met,ProfileId::Kinoko};
    auto& id=battle.ids[battle.slot++%3];
    if(id && ready(mgr->searchById(ActorUniqueID(id))))return;
    ActorBase::CreateInfo info{};
    info.profileId=profiles[index%4];info.parentId.invalidate();
    info.layer=p->layer;info.position=pos;
    if(auto* a=mgr->create(&info)){
        id=a->getId().getValue();
        campaign::trace("boss morph",info.profileId,id,unsigned(pos.x),unsigned(-pos.y));
    }
}
static void signal(const Event& e,float z,PlayerObject* p) {
    Vec3f q(e.where.x,e.where.y-floorDepth,z+7);
    unsigned snd=0;
    unsigned fx=BR_Mr_LandSmokeStar_2;
    switch(e.signal) {
        case Signal::Warp:snd=SE_BOSS_CMN_MAGIC_DISAPP;break;
        case Signal::Charge:snd=SE_BOSS_CMN_MAGIC_MAKE;break;
        case Signal::Cast:snd=SE_BOSS_CMN_MAGIC_SHOT;break;
        case Signal::Fire:snd=SE_BOSS_KOOPA_FIRE_SHOT;fx=BR_Cm_FireballHit;break;
        case Signal::Wall:fx=BR_Mr_Electric_2;break;
        case Signal::Dash:snd=SE_BOSS_CMN_JUMP_S;fx=BR_Mr_DashSmoke;break;
        case Signal::Crash:snd=SE_BOSS_CMN_SMART_SHELL_CRASH;fx=BR_Mr_Electric_2;break;
        case Signal::Spawn:summon(e.index,q,p);snd=SE_BOSS_CMN_MAGIC_DISAPP;break;
        case Signal::Burst:fx=BR_Cm_FireballHit;break;
        case Signal::Bomb:snd=SE_BOSS_MOR_BALL_APPEAR;break;
        case Signal::Launch:snd=SE_BOSS_MORTON_STAMP;fx=BR_Oj_ShockWave;break;
        case Signal::Hit:
            snd=e.index==3?SE_BOSS_CMN_STOMPED_LAST1:SE_BOSS_CMN_STOMPED;
            fx=BR_Bs_BossHit_1;
            campaign::trace("boss hit",campaign::levelKey(),e.index,battle.game.age);
            break;
        case Signal::Finish:snd=SE_BOSS_CMN_DAMAGE_LAST;fx=BR_Mr_LandSmokeStar;break;
    }
    if(snd)playSfx(snd,q,false);
    if(e.signal==Signal::Fire){
        Vec3f scale(.48f,.48f,.48f);
        spawnEffect(fx,q,nullptr,&scale);
    }else spawnEffect(fx,q);
}
static void tick(PlayerObject* p,const ice::Box& marker,float z) {
    auto kind=room();
    if(kind==Fight::None || !p || p->isChangeActive)return;
    auto& g=battle.game;
    if(g.kind!=kind){
        if(g.kind!=Fight::None)clear();
        if(!setup(kind))return;
    }
    if(g.done)return;
    using K=PlayerKey;
    unsigned held=p->key.buttonsHeld,edge=p->key.buttonsPressed;
    Body b={{marker.x,marker.y+floorDepth},marker.r,marker.h,p->speed.y,
            int(bool(held&K::BUTTON_RIGHT))-int(bool(held&K::BUTTON_LEFT)),
            int(bool(held&K::BUTTON_UP))-int(bool(held&K::BUTTON_DOWN)),
            bool(held&K::BUTTON_JUMP),bool(edge&(kind==Fight::Duel?
                K::BUTTON_JUMP|K::BUTTON_RUN|K::BUTTON_ACTION:K::BUTTON_JUMP)),
            p->isStatus(PlayerStatus::cHipAttackFall)||p->isStatus(PlayerStatus::cHipAttackLand),
            p->starTimer!=0 || p->powerup==Powerup::cMega};
    auto out=g.step(b);
    if(out.move) {
        p->position.x=out.foot.x;p->position.y=out.foot.y-floorDepth;
        p->speed.y=0;
        if(out.seat)p->speed.x=p->speedX=0;
    }
    if(out.jump) {
        p->setJump(out.jump,p->speedX,true,0,0,false);
        p->speed.y=out.jump;
    }
    for(unsigned i=0;i<out.count;++i)signal(out.events[i],z,p);
    if(kind==Fight::Mage && !g.cooldown && !g.defeat && g.cycle>=69 && g.cycle<124)
        battle.charge.follow(BR_Bs_BossMagicGlow,{g.boss.x+g.facing*15,g.boss.y+26},z,.65f);
    else battle.charge.stop();
    if(g.shot.ticks){
        if(kind==Fight::Mage){
            battle.shot.follow(BR_Bs_BossMagicGlow_2,g.shot.p,z,.56f);
            battle.tail.follow(BR_Bs_BossMagicTail_1,g.shot.p,z,.80f);
        }else battle.shot.follow(BR_Em_Fireball,g.shot.p,z,.91f);
    }else {battle.shot.stop();battle.tail.stop();}
    if(out.damage!=Hazard::None)
        p->setDamage(p,out.damage==Hazard::Fire?DamageType::cFire:
                        out.damage==Hazard::Shock?DamageType::cElectric:DamageType::cNormal);
    if(out.clear) {
        auto* area=BsArea::instance;
        if(area && area->pauseState==BsArea::PauseType::NONE){
            campaign::trace("boss clear",campaign::levelKey(),g.hits,g.age);
            g.done=true;
            area->exitLevel();
        }
    }
#ifdef TWIN_DEBUG
    if(g.age%48==1)
        campaign::trace("boss frame",g.age,unsigned(g.boss.x),unsigned(g.boss.y>0?g.boss.y:0),unsigned(g.kind));
#endif
}
} // namespace exclusive
