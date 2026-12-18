// Experimental single-player binding. Targets the US Gold symbol map only.
// No ROM contents, original models, or changes to on-disk player/save enums.
#include "course/CourseActorMgr.h"
#include "gfx/M2d.h"
#include "course/TileMgr.h"
#include "course/BgScrollMgr.h"
#include "course/ProfileId.h"
#include "actors/ScoreMgr.h"
#include "player/PlayerMgr.h"
#include "collider/RectCollider.h"
#include "effect/EffectId.h"
#include "sound/SoundId.h"
#include "sys/Common.h"
#include "sead/basis/seadNew.h"
#include "sead/heap/seadHeapMgr.h"
#include "IceCore.hpp"
#include "CarryPose.hpp"
#include "Terrain.hpp"
#include "course/ActorCoinMgr.h"
#include "FrozenPose.hpp"
#include "IceArt.hpp"
#include "ShotArt.hpp"
#include "IceBloom.hpp"
#include "FreezeRules.hpp"
#include "SuitPose.hpp"
#include "SuitAudio.hpp"
#include "WiiPickup.hpp"
#include "scene/ScCourse.h"
#include "scene/ScCourseSelect.h"
#include "item/ItemMgr.h"
#include "Reserve.hpp"

mw_pre(0x001B0568)
void iceStreamLocation(Resource* resource) {
    dynamicgfx::prepare(resource);
}

namespace {
using namespace ice;
static Sim sim;
static bloom::Bloom nativeBud;
static prize::Item tryOn[2];
static art::Flurries flakes;
static int owner;
static bool session,departing;
static bool flower, powered;
using outfit::Form;
static Form form,retained,pending;
static outfit::Wardrobe wardrobe;
static outfit::Moves moves;
static int nativeVolley;
static bool flightView,scripted,inPipe,airborne;
static outfit::Playback playback;
static poses::PipeClearance clearance;
static Form blink;
static unsigned blinkTicks;
static outfit::Channel channel;
static Box bud, marker;
static float budFall;
static PlayerKey* controls;
static MarioModel* activeRig;
static bool picker, wasTouched;
static int choice;
static unsigned choiceAge;
static bool shootReady;
static float releaseX,releaseY;
static int releaseDir;
// The first 1199 sound events remain untouched. sound.py appends these
// ice actions first, then the new suit actions. All 14 carry voices
// use identical DSP data and coefficients on both discs.
enum IceSound : u32 {
    LiftChirp=0x010004af, Cast, Freeze, Land, Slide, Thaw, Break, Pop,
    SpinCue, TwirlCue, LaunchCue, GustCue, DiveCue, DrillCue, RotorCue,
    SurfCue, SkipCue, StrokeCue, KickCue, BellyCue, PenguinCue, PropellerCue,
    LaunchVoice, BellyVoice=LaunchVoice+6,
    IceGrow=BellyVoice+6, RollCue, ImpactCue, FootMario, FootLuigi, WaterPipeCue, VolleyCast
};
static unsigned liftVoice,throwVoice,flightVoice,slideVoice;
static void suitAudio(PlayerObject* p,Form previous) {
    channel.start(moves);
    if(!channel.consumeGrowth(form) && form!=previous && outfit::suit(form))
        playSfx(form==outfit::Penguin?PenguinCue:PropellerCue,p->position,false);
    const int voice=activeRig && activeRig->isLuigi?3:0;
    if(moves.event==outfit::Launch) {
        playSfx(LaunchVoice+voice+flightVoice,p->position,false);
        flightVoice=flightVoice==2?0:flightVoice+1;
    } else if(moves.sliding() && moves.age==2) {
        // Down can start a pipe on the same frame as a running dive.
        // Confirm the slide has survived the stage's input check.
        playSfx(BellyVoice+voice+slideVoice,p->position,false);
        slideVoice=slideVoice==2?0:slideVoice+1;
    }
    if(moves.event!=outfit::Quiet && moves.event!=outfit::BellyStart && moves.event!=outfit::Dive) {
        const u32 cue=SpinCue+unsigned(moves.event)-1;
        playSfx(cue,p->position,false);
    }
    if(moves.mode==outfit::Drill)playSfxWhileCalled(DiveCue,p->getId(),p->position);
    if(moves.sliding() && moves.age>1 && !moves.heldJump) {
        // Surf writes the integer speed to the sequence's first local
        // variable. The dry loop manages its own pitch ramp.
        if(moves.onWater)
            playSfxWhileCalled(SurfCue,p->getId(),Vec2f(p->position.x,p->position.y),s16(absval(moves.x)));
        else playSfxWhileCalled(BellyCue,p->getId(),p->position);
    }
}
static Powerup lastForm;

// The stage owns the actor. Keep its ID across frames and resolve it again
// before touching it. A frozen actor cannot simultaneously hurt the player.
struct Shell {
    alignas(RectCollider) unsigned char storage[sizeof(RectCollider)];
    RectCollider* rect;
    float ox,oy;
    bool inList;
    unsigned onGround;
    // A tower's default virtual removal only unlinks its main shape.
    // Keep the residual components until the same live owner thaws.
    ActorCollisionCheck* extra[16];
    int count;
    bool suspend(ActorBase* a) {
        auto* mgr=ActorCollisionCheckMgr::instance();
        count=0;
        a->removeCollisionCheck();
        for(auto* n=mgr->activeList.front();n;n=n->next) {
            auto* part=n->obj;
            if(!part || part->owner!=a) continue;
            if(count>=16) { count=0; a->addCollisionCheck();return false; }
            extra[count++]=part;
        }
        for(int j=0;j<count;j++)mgr->removeFromList(extra[j]);
        return true;
    }
    void resume(ActorBase* a) {
        auto* mgr=ActorCollisionCheckMgr::instance();
        if(mgr) {
            a->addCollisionCheck();
            for(int j=0;j<count;j++) {
                auto* c=extra[j];
                if(c->owner==a && !mgr->activeList.contains(&c->listNode))mgr->addToList(c);
            }
        }
        count=0;
    }
    void attach(ActorBase* a,const Block& b) {
        if(inList) return;
        auto* bg=ActorBgCollisionMgr::instance();
        if(!bg) return;
        const float r=b.body.r, h=b.body.h*.5f;
        RectCollider::Info info={Vec2f(ox,oy+h),Vec2f(r,h),Vec2f(-r,h),Vec2f(r,-h),0};
        rect=new(storage) RectCollider();
        rect->setup(a,info);
        rect->setType(BgCollision::TYPE_SOLID_ICY);
        bg->addToList(*rect);
        inList=true;
    }
    void detach() {
        if(!rect) return;
        auto* bg=ActorBgCollisionMgr::instance();
        if(bg && inList && bg->activeListContains(*rect)) bg->removeFromList(*rect);
        inList=false;
        rect->~RectCollider();
        rect=nullptr;
    }
};
static Shell shells[maxBlocks];

static ActorBase* actor(int id) {
    auto* m=CourseActorMgr::instance();
    return m ? m->searchById(ActorUniqueID(id)) : nullptr;
}
static bool ready(ActorBase* a) {
    return a && a->isActorActive() && !a->isDeleteRequested() && !a->deleteLater;
}
// Multiple active collision boxes may form a single plant, tower or Pokey.
// Merge only parts with the exact same owner, never the spawn controller.
static bool shape(ActorCollisionCheck* c,Box& box) {
    auto* a=c->owner;
    const auto& h=c->info;
    if(!(h.halfSize.x>0 && h.halfSize.x<=96 && h.halfSize.y>0 && h.halfSize.y<=160)) return false;
    box={a->position.x+h.centerOffset.x,a->position.y+h.centerOffset.y-h.halfSize.y,
         h.halfSize.x,h.halfSize.y*2};
    return true;
}
static bool hitbox(const ActorCollisionCheck* c) {
    if(!c || c->flag==2 || !c->owner) return false;
    auto t=c->info.kind;
    return t==ActorCollisionCheck::KIND_ENEMY || t==ActorCollisionCheck::KIND_BULLET ||
           t==ActorCollisionCheck::KIND_PROJECTILE;
}
struct Game {
    unsigned layer;
    float z;
    Tile tile(float x,float y) const {
        if(x<0 || x>=65535 || y>0 || y<=-65535 || !TileMgr::instance) return Tile::Air;
        const u64 bits=TileMgr::instance->getTileBehavior((u32)x,(u32)-y,true);
        return sampleTile(bits,x,-y);
    }
    bool water(const Box&,float& y) const {
        auto* m=TileMgr::instance;
        if(!m || m->liquidType!=TileMgr::LIQUID_TYPE_WATER) return false;
        y=m->liquidLevel; return true;
    }
    bool hostileLiquid(const Box& b) const {
        const auto* m=TileMgr::instance;
        return m && (m->liquidType==TileMgr::LIQUID_TYPE_LAVA ||
                     m->liquidType==TileMgr::LIQUID_TYPE_POISON) &&
               b.y<m->liquidLevel;
    }
    bool target(const Box& test,Target& out) const {
        auto* mgr=ActorCollisionCheckMgr::instance();
        if(!mgr) return false;
        for(auto* n=mgr->activeList.front();n;n=n->next) {
            auto* c=n->obj;
            if(!hitbox(c)) continue;
            auto* a=c->owner;
            Kind kind;
            if(!ready(a) || a->layer!=layer || !a->doExecute || !a->visible ||
               !classify(a->profileId,kind)) continue;
            Box r;
            if(!shape(c,r))continue;
            // A pipe plant may still have a one-pixel strip registered
            // while completely hidden behind the lip.
            if(a->profileId>=ProfileId::DokanPakkunUp && a->profileId<=ProfileId::DokanFirePakkunRight &&
               (r.r<3 || r.h<6))continue;
            Box sensor=r;
            fit(a->profileId,sensor);
            if(!test.touches(sensor))continue;
            float left=r.x-r.r,right=r.x+r.r,bottom=r.y,top=r.top();
            for(auto* m=mgr->activeList.front();m;m=m->next) {
                auto* part=m->obj;
                Box q;
                if(c==part || !hitbox(part) || part->owner!=a || !shape(part,q)) continue;
                left=minf(left,q.x-q.r); right=maxf(right,q.x+q.r);
                bottom=minf(bottom,q.y); top=maxf(top,q.top());
            }
            // Refuse extreme or malformed compound shapes without removing an actor.
            if(right-left>128 || top-bottom>192) kind=Kind::Immune;
            out={a->getId().getValue(),kind,{(left+right)*.5f,bottom,(right-left)*.5f,top-bottom}};
            fit(a->profileId,out.body);
            if(kind==Kind::Cruise) {
                out.vx=clamp(a->position.x-a->lastPosition.x,-5,5);
                out.vy=clamp(a->position.y-a->lastPosition.y,-5,5);
                if(!out.vx && !out.vy) out.vx=a->direction==Direction::cLeft?-1.5f:1.5f;
            }
            return true;
        }
        return false;
    }
    bool capture(int i,const Block& b) {
        auto* a=actor(b.enemy.id);
        if(!ready(a) || !ActorBgCollisionMgr::instance() || !ActorCollisionCheckMgr::instance()) return false;
        Shell& s=shells[i];
        if(!s.suspend(a))return false;
        frostpose::poses[i].clear();
        s.onGround=0;
        s.ox=b.body.x-a->position.x; s.oy=b.body.y-a->position.y;
        a->doExecute=false; a->visible=true;
        s.attach(a,b);
        flakes.start(b.body,art::Event::Cast);
        playSfx(Freeze,Vec3f(b.body.x,b.body.y,z),false);
        return true;
    }
    bool live(int,const Block& b) { return ready(actor(b.enemy.id)); }
    void sync(int i,const Block& b) {
        auto* a=actor(b.enemy.id);
        if(!ready(a)) return;
        Shell& s=shells[i];
        if(b.phase==Phase::Held && activeRig && sim.motion.active) {
            const auto& motion=sim.motion;
            const float join=motion.lifting()?minf(1,motion.age/8.f):1.f;
            sim.blocks[i].body.x+=poses::horizontal(motion,*activeRig,form==outfit::Penguin)*join;
        }
        // The renderer translates each part of the paused model with its shell.
        a->visible=true;
        a->lastPosition=a->position;
        a->position.x=b.body.x-s.ox; a->position.y=b.body.y-s.oy;
        bool sliding=b.phase==Phase::Sliding && b.dy==0.f;
        if(sliding) {
            if(!s.onGround)playSfx(Land,a->position,false);
            s.onGround=6;
            playSfxWhileCalled(Slide,a->getId(),a->position);
        }
        if(!sliding && s.onGround)--s.onGround;
        if(b.phase==Phase::Buoyant && b.bob==1) {
            flakes.start(b.body,art::Event::Spray);
            playSfx(SE_O_COMMON_UP_WATER,Vec3f(b.body.x,b.body.y,z),false);
        }
        if(b.solid()) {
            s.attach(a,b);
            if(s.rect) s.rect->execute();
        } else s.detach();
    }
    void release(int i,const Block& b,End reason) {
        shells[i].detach();
        auto* a=actor(b.enemy.id);
        if(!ready(a)) return;
        if(reason==End::Thaw) {
            a->doExecute=true; a->visible=true;
            if(session && b.phase!=Phase::Sinking) {
                burst(b.body);
                playSfx(Thaw,a->position,false);
                flakes.start(b.body,art::Event::Cast);
            }
            shells[i].resume(a);
        } else {
            if(reason==End::Smash) {
                flakes.start(b.body,art::Event::Crack);
                playSfx(Break,Vec3f(b.body.x,b.body.y,z),false);
                reward(b.body,ScoreMgr::RewardType::cPoints100);
            }
            a->requestDelete();
        }
    }
    void defeat(const Target& t) {
        auto* a=actor(t.id);
        if(!ready(a))return;
        if(t.kind==Kind::Quench || t.kind==Kind::Fire || t.kind==Kind::Geyser) {
            flakes.start(t.body,art::Event::Cast);
            playSfx(SE_E_Bubble_EXTINCT,Vec3f(t.body.x,t.body.y,z),false);
        }
        if(t.kind==Kind::Quench) burst(t.body);
        else reward(t.body,ScoreMgr::RewardType::cPoints200);
        a->requestDelete();
    }
    void reward(const Box& b,ScoreMgr::RewardType points) {
        burst(b);
        if(auto* coins=ActorCoinMgr::instance()) {
            ActorCoinMgr::CoinJumpInfo ci{};
            ci.position=Vec3f(b.x,b.top(),z);
            ci.numCoins=1;
            ci.upwardThrust=16;
            coins->createCoinJump(ci,true,false);
        }
        if(auto* scores=ScoreMgr::instance())
            scores->addScore(Vec3f(b.x,b.top(),z),points,0,true);
    }
    void burst(const Box& b) {
        spawnEffect(BR_Oj_HitIce,Vec3f(b.x,b.y+.5f*b.h,z));
    }
    void pop(const Box& b) {
        burst(b);
        playSfx(Pop,Vec3f(b.x,b.y,z),false);
    }
    void splash(float x,float y) {
        flakes.start({x,y,6,0},art::Event::Spray);
        playSfx(SE_P_FireBall_SPLASH,Vec3f(x,y,z),false);
    }
};

// A separate renderer keeps the original HUD and model buffers untouched.
// Allocate it only when the first shot needs a draw pass.
alignas(SimpleRenderer) static unsigned char renderSpace[sizeof(SimpleRenderer)];
static SimpleRenderer* draw;
static art::Painter painter;
static unsigned frame;
static Game game;
}

// Native collection and reserve drop. The course and HUD continue to own
// the stock item, touch gating, falling behavior, sounds and collisions.
static reserve::Box pocket;
static bloom::Bloom reserveBud;
static prize::Item reservePrizes[2];
static ItemBase* drawingGift;

static bool stockEnabled() {
    return session && ScCourse::instance() && controls &&
           (!StageInfo::instance() || StageInfo::instance()->mode==0);
}
static void stash(Powerup outgoing,Form previous) {
    if(!stockEnabled())return;
    auto give=reserve::outgoing(unsigned(outgoing),previous);
    if(give.id==reserve::Empty)return;
    auto* course=ScCourse::instance();
    auto* data=course->getPlayerStateData();
    unsigned current=data->inventoryItems[0];
    // Standard Star and Gold reserve items keep their in-game priority.
    if(current==2 || (current==7 && give.id!=7))return;
    if(current==give.id && pocket.stored==give.form)return;
    pocket.writing=true;
    course->setStockItemId(0,give.id);
    course->giveStockItem(give.id,0);
    pocket.writing=false;
    pocket.replace(data->inventoryItems[0]==give.id?give.form:outfit::Plain);
}

// Ordinary rewards, including the delayed animation of the native item
// flying into the box, retire the previous identity when they take over.
mw_bl(0x00350AF8)
void iceReceiveStock(PlayerStateData* data,u8 item,s8 player) {
    data->setInventoryItem(item,player);
    if(session && player==0 && !pocket.writing && ScCourse::instance() &&
       ScCourse::instance()->getPlayerStateData()==data)pocket.replace(outfit::Plain);
}

mw_bl(0x0041BDA8)
bool iceCanStore(PlayerStateData* data,s8 player,u8 prior,u8 item) {
    if(player==0 && stockEnabled() && item==reserve::Flower) {
        if(pocket.receiving)return false;
        // Non-flower collector, e.g. Super Leaf, displaced a custom suit.
        if(form!=outfit::Plain) {
            stash(Powerup::cFire,form);
            return false;
        }
    }
    return reinterpret_cast<bool(*)(PlayerStateData*,s8,u8,u8)>(0x004ad8d0)(data,player,prior,item);
}

// Track the actual spawned actor ID. An ordinary Fire Flower falling
// alongside the reserved item must never inherit its color or abilities.
mw_bl(0x002934BC)
ItemBase* iceReleaseStock(const ItemMgr* mgr,const Vec3f& pos,s64 sprite,ItemType type) {
    auto* item=mgr->createItem(pos,sprite,type);
    if(item && stockEnabled() && type==ItemType::cFlower && pocket.stored!=outfit::Plain)
        pocket.release(item->getId().getValue());
    return item;
}

mw_bl(0x001D2BC4)
bool iceCollectFlower(ItemBase* item,ItemBase::CollectionStatus status,s8 player) {
    using Status=ItemBase::CollectionStatus;
    if(!stockEnabled() || player!=0 || status==Status::cNone)
        return item->handleCollection(status,player);
    const int id=item->getId().getValue();
    const auto incoming=pocket.find(id);
    auto* p=PlayerMgr::instance()?PlayerMgr::instance()->getPlayer(0):nullptr;
    if(!p || &p->key!=controls || (incoming==outfit::Plain && form==outfit::Plain))
        return item->handleCollection(status,player);
    const Form previous=form;
    const bool fire=p->powerup==Powerup::cFire;
    // Gold would otherwise count every same-ID swap as a duplicate.
    pocket.receiving=fire;
    const bool collected=item->handleCollection(fire?Status::cApply:status,player);
    pocket.receiving=false;
    if(!collected)return false;
    pocket.forget(id);
    if(fire) {
        stash(Powerup::cFire,previous);
        form=incoming;
        pending=outfit::Plain;
        if(previous!=incoming) {
            const u32 cue=incoming==outfit::Penguin?u32(PenguinCue):incoming==outfit::Propeller?
                u32(PropellerCue):incoming==outfit::Ice?u32(IceGrow):u32(SE_PLY_CHANGE_BIG);
            playSfx(cue,p->position,false);
            game.burst(marker);
        }
    } else if(status==Status::cApply) {
        pending=incoming;
    } else if(incoming!=outfit::Plain) {
        stash(Powerup::cFire,incoming);
    }
    powered=outfit::cold(form);
    shootReady=false;
    return true;
}

mw_bl(0x0041E3A0)
void iceGiftDraw(Renderer* render,SkeletalModelWrapper* model) {
    auto* gift=drawingGift;
    if(session && gift) {
        const auto f=pocket.find(gift->getId().getValue());
        auto pos=gift->position;
        ice::Box bounds={pos.x,pos.y,8,16};
        if(f==outfit::Ice && reserveBud.model) {
            reserveBud.present(bounds,pos.z);
            return;
        } else if(outfit::suit(f)) {
            int k=f==outfit::Propeller;
            auto& suit=reservePrizes[k];
            if(suit.model) {
                suit.active=true;
                suit.box=bounds;
                suit.present(k,frame,pos.z);
                return;
            }
        }
    }
    render->drawModel(model);
}

static void prepareGifts() {
    for(auto& t:pocket.falling) {
        if(t.form==outfit::Ice) {
            if(auto* heap=sead::HeapMgr::instance())reserveBud.make(heap->getCurrentHeap());
        } else if(outfit::suit(t.form)) {
            int j=t.form==outfit::Propeller;
            reservePrizes[j].make(j);
        }
    }
}

namespace {
static void reset() {
    // Prior-frame draws can still reference the pickup and suit models.
    if(session || draw)dynamicgfx::finishDraws();
    // The native game already carries Fire between pipes. Remember only
    // which flavour it was until the next live form can be checked.
    if(session)retained=departing?outfit::Plain:form;
    departing=false;
    if(flightView && PlayerMgr::instance()) {
        auto* p=PlayerMgr::instance()->getPlayer(0);
        if(p && &p->key==controls && p->scrollMode==2)p->scrollMode=0;
    }
    playback.reset();clearance={};inPipe=airborne=false;
    flightView=false;scripted=false;channel={};blink=outfit::Plain;blinkTicks=0;
    if(wardrobe.worn!=outfit::Plain && PlayerMgr::instance()) {
        auto* p=PlayerMgr::instance()->getPlayer(0);
        if(p && &p->key==controls) wardrobe.equip(p,outfit::Plain);
    }
    nativeBud.clear();
    reserveBud.clear();
    for(auto& item:reservePrizes)item.clear();
    pocket.finishRoom();drawingGift=nullptr;
    for(auto& item:tryOn)item.clear();
    session=false;
    frostrender::clear();
    sim.clear(game);
    flakes={};
    flower=powered=false;
    form=pending=outfit::Plain;wardrobe={};moves={};nativeVolley=0;
    controls=nullptr;activeRig=nullptr; frame=0; picker=false; wasTouched=false; choice=0;choiceAge=0; shootReady=false;
}
static void quad(float x,float y,float w,float h,const sead::Color4f& color,float depth) {
    draw->setColor(color);
    draw->drawQuad(Vec3f(x,y,game.z+depth),Vec2f(w,h),Vec3i(0,0,0),Vec3f(1,1,1),game.z+depth);
}
} // namespace

// Ground skids also have a native looping emitter. Suppress only the
// active Penguin's own slip cloud while on its belly. Ordinary dashes,
// landings, braking, other actors and special terrain use their own calls.
mw_bl(0x001F79C4)
u32 iceSlipCloud(int player,UnkEffectType* handle,u32 effect,const Vec3f* at,
                 const Vec3i* angle,const Vec3f* scale) {
    if(session && controls && !scripted && form==outfit::Penguin && moves.sliding() &&
       effect>=BR_Mr_SlipSmoke && effect<=BR_Mr_SlipSmoke_3 && PlayerMgr::instance()) {
        auto* p=PlayerMgr::instance()->getPlayer(0);
        if(p && &p->key==controls && &p->slipEffect==handle)return 0;
    }
    using Emit=u32(*)(int,UnkEffectType*,u32,const Vec3f*,const Vec3i*,const Vec3f*);
    return reinterpret_cast<Emit>(0x001D0C00)(player,handle,effect,at,angle,scale);
}

// The map owns a second MarioModel. Bind only the model passed by the
// CourseSelectPlayer matrix update, never the title or character preview.
static MarioModel* mapRig;
static outfit::Moves mapMoves;
static outfit::Playback mapPlay;
static bool mapMoving;

mw_bl(0x002C85AC)
void iceMapMatrix(MarioModel* rig,const Mtx34* m) {
    if(!rig || !m)return;
    rig->setBaseMtx(m);
    if(session || !ScCourseSelect::instance)return;
    const Form visible=rig->curPowerupId==Powerup::cFire?retained:outfit::Plain;
    if(mapRig!=rig || mapMoves.form!=visible) {
        mapPlay.reset();
        mapMoves.reset(visible);
    }
    mapRig=rig;
    wardrobe.dress(rig,visible);
    if(visible==outfit::Plain)return;
    ++mapPlay.tick;
    const auto a=rig->currAnimId;
    mapMoving=a==AnimId::cWalk || a==AnimId::cRun || a==AnimId::cB_Dash;
    mapMoves.walk+=mapMoving?3.75f:0.f;
    if(mapMoves.walk>=60.f)mapMoves.walk-=60.f;
    if(visible==outfit::Propeller) {
        mapMoves.rotor=(mapMoves.rotor+(mapMoving?2550u:850u))&65535u;
        wardrobe.rotor(mapMoves.rotor);
    }
}

// A body may change size during growth, a hit, or the map handoff.
// Require a live complete skeleton before making any of the 15 writes.
static bool poseReady(const MarioModel& rig,SkeletalModelWrapper* body) {
    if(!body || !body->getModel())return false;
    const int count=body->getBoneCount();
    if(count<15)return false;
    unsigned used=0;
    for(int j=7;j<22;++j) {
        const int id=rig.boneIdxs[j];
        if(id<0 || id>=count || id>=22 || (used&(1u<<id)))return false;
        used|=1u<<id;
    }
    return true;
}
static void mapBody(AnimBlendingCalcRatio* blend,SkeletalModelWrapper* body) {
    if(!ScCourseSelect::instance || !mapRig || !body || &mapRig->blendCalc!=blend ||
       !outfit::suit(mapMoves.form) || mapRig->curPowerupId!=Powerup::cFire || !poseReady(*mapRig,body))return;
    wardrobe.fit(*mapRig,*body);
    auto anim=mapRig->currAnimId;
    unsigned at=mapPlay.phase(anim);
    // The native map controls all node travel, entry jumps, celebrations
    // and pipe warps. Only apply Penguin's authored stance and run cycle.
    auto stage=poses::Native;
    if(mapMoves.form==outfit::Penguin && (mapMoving || anim==AnimId::cWaitSelect ||
       anim==AnimId::cWait || anim==AnimId::cWait2 || anim==AnimId::cWait3)) {
        const auto sample=outfit::choose(mapMoves,mapMoving?AnimId::cWalk:AnimId::cWait,at,false,false,false);
        outfit::pose(mapMoves,*mapRig,*body,sample);
        stage=sample.stage;
    }
    mapPlay.settle(stage,*mapRig,*body);
}

// Request Mega models with the course resources. Loading them at title
// time can run the graphics setup before textures are available. Normal
// course teardown owns and unloads all three RES_LOAD_MODE_COURSE files.
mw_bl(0x002E3AE4)
void iceCourseForms() {
    mapRig=nullptr;
    auto* resources=ResourceMgr::instance;
    auto* names=reinterpret_cast<const sead::SafeString*>(0x0061e0f4);
    if(resources)for(int i=0;i<3;++i) {
        if(!resources->getResource(names[i]))
            resources->loadFile2(names[i],0x20000,0x30000,0x20000,false,*reinterpret_cast<const sead::SafeString*>(0x006032f0));
    }
    for(int i=0;i<2;++i)prize::Item::fetch(resources,i);
    ResourceMgr::loadCourseMergedModelResources();
}

static outfit::Contact contact(PlayerObject* p) {
    auto bg=[p](int f){return p->isNowBgCross(f);};
    auto st=[p](int f){return p->isStatus(f);};
    bool swim=st(PlayerStatus::cSwim);
    bool wet=bg(BgCross::cWaterTouch)||bg(BgCross::cWaterShallow)||swim;
    bool blocked=scripted || p->isInDemo || st(PlayerStatus::cInsideDokan) ||
       st(PlayerStatus::cGoalPoleTouched) || st(PlayerStatus::cDemoControl) ||
       st(PlayerStatus::cPole) || st(PlayerStatus::cTarzanRope) || st(PlayerStatus::cKaniHang) || !activeRig || p->isCarry() || sim.motion.active ||
       st(PlayerStatus::cStunned) || st(PlayerStatus::cOutOfPlay) || st(PlayerStatus::cStone) ||
       st(PlayerStatus::cStopExecute) || st(PlayerStatus::cHang) || st(PlayerStatus::cVine) ||
       st(PlayerStatus::cQuake) || p->powerup==Powerup::cMega;
    if(activeRig && outfit::locked(moves,activeRig->currAnimId,
            st(PlayerStatus::cHipAttackFall) || st(PlayerStatus::cHipAttackLand) ||
            st(PlayerStatus::cHipAttackStandUp)))blocked=true;
    bool surface=false;
    if(auto* map=TileMgr::instance)
        surface=map->liquidType==TileMgr::LIQUID_TYPE_WATER && p->position.y>map->liquidLevel-19.f &&
                p->position.y<map->liquidLevel+5.f;
    const bool propel=form==outfit::Propeller && !blocked;
    const bool wallJump=propel && p->stateMgr.getStateID()==&PlayerObject::StateID_WallJump;
    return {bg(BgCross::cFoot),bg(BgCross::cHead),bg(BgCross::cWallTouchL)||bg(BgCross::cWallPressL),
        bg(BgCross::cWallTouchR)||bg(BgCross::cWallPressR),bg(BgCross::cIce),wet,swim,blocked,
        p->speedX,p->speed.y,p->direction==Direction::cLeft?-1:1,surface,
        propel && st(PlayerStatus::cWallSlide),wallJump};
}

// Only the normal growth tail call, shared by mushroom and flower.
// Reuse the native timing and mixer when Gold queued a new suit.
mw_b(0x00278f48)
void* suitGrowth(void* audio,u32 id) {
    if(session && id==SE_PLY_CHANGE_BIG && pending!=outfit::Plain) {
        channel.growth=pending;
        id=pending==outfit::Ice?IceGrow:pending==outfit::Penguin?PenguinCue:PropellerCue;
    }
    return reinterpret_cast<void*(*)(void*,u32)>(0x00139b0c)(audio,id);
}

// These are the two actor paths that tolerate an unavailable sound
// handle. Player requests only. Keep the same engine path for every
// other sound and the original water-pipe routing for native forms.
static void* courseSound(void* self,u32 ownerId,u32 id,u32 arg,u32 options) {
    if(session && controls) {
        // Gold has already moved the player and camera on exit. Let the
        // native sound actor supply the destination position and handle.
        // The last free-control marker can still point to the other room.
        if(id==SE_PLY_WATER_DOKAN_IN_OUT && form!=outfit::Plain)
            id=WaterPipeCue;
        if(!scripted && channel.suppress(moves,id))return nullptr;
        if(form!=outfit::Plain) {
            if(id==SE_PLY_ROLLING)id=RollCue;
            if(id==SE_PLY_HIP_ATTACK)id=ImpactCue;
        }
    }
    return reinterpret_cast<void*(*)(void*,u32,u32,u32,u32)>(0x0048601c)(self,ownerId,id,arg,options);
}
mw_bl(0x00213964)
void* suitLoop(void* self,u32 who,u32 id,u32 arg,u32 opt) {
    return courseSound(self,who,id,arg,opt);
}
mw_bl(0x00213afc)
void* suitNote(void* self,u32 who,u32 id,u32 arg,u32 opt) {
    return courseSound(self,who,id,arg,opt);
}

static void footstep(PlayerObject* p,int id) {
    if(session && &p->key==controls && form==outfit::Penguin && !inPipe && !isPaused) {
        if(outfit::floorStep(id)) {
            if(!moves.sliding() && moves.mode!=outfit::Paddle)
                playSfx(activeRig && activeRig->isLuigi?FootLuigi:FootMario,p->position,false);
            return;
        }
        if(outfit::floorLand(id)) id=SE_PLY_LAND_PNGN;
    }
    p->playFootstepSound(id);
}
mw_b(0x001ef2f0)
void suitLanding(PlayerObject* p,int id) {footstep(p,id);}
mw_b(0x001f169c)
void suitStep(PlayerObject* p,int id) {footstep(p,id);}
mw_bl(0x0027033c)
void suitFootL(PlayerObject* p,int id) {footstep(p,id);}
mw_bl(0x00270aac)
void suitFootR(PlayerObject* p,int id) {footstep(p,id);}

// Run the normal keys first. Limit input only on the active player's
// lift, leaving the run button available for the release check.
mw_bl(0x001FF354)
void iceControls(PlayerKey* keys) {
    keys->execute();
    if(!session || controls!=keys || isPaused || scripted)return;
    PlayerObject* p=reinterpret_cast<PlayerObject*>(reinterpret_cast<u8*>(keys)-0x10e0);
    if(p->isInDemo || p->isStatus(PlayerStatus::cInsideDokan) || p->isStatus(PlayerStatus::cGoalPoleTouched))return;
    channel.tick();
    auto c=contact(p);
    if(form==outfit::Penguin && c.ice && !c.blocked && !moves.sliding()) {
        p->offNowBgCross(BgCross::cIce);p->onNowBgCross(BgCross::cIceNoSlip);
    }
    moves.controls(c,keys->buttonsHeld,keys->buttonsPressed);
    if(moves.event==outfit::Dive && !c.floor) {
        // Gold normally requires neutral, Down, then four held samples.
        // Feed the final sample through its normal ground-pound gate so
        // brick, question block and enemy contacts run in the game.
        keys->_91=keys->hipAttackHoldStart=1;
        keys->hipAttackHoldCount=3;
        keys->buttonsHeld&=~PlayerKey::BUTTON_UP;
    }
    if(!sim.motion.active)return;
    u32 mask=PlayerKey::BUTTON_ACTION|PlayerKey::BUTTON_DOWN;
    if(sim.motion.locked())mask|=PlayerKey::BUTTON_LEFT|PlayerKey::BUTTON_RIGHT|PlayerKey::BUTTON_JUMP;
    keys->buttonsHeld&=~mask;
    keys->buttonsPressed&=~mask;
}

// Growth and damage alternate the rendered form independently of the
// logical power-up. Change the shared vertex streams with each flash.
static void displayForm(PlayerObject* p) {
    if(!activeRig)return;
    Form visible=outfit::Plain;
    if(activeRig->curPowerupId==Powerup::cFire) {
        visible=form;
        if(form==outfit::Plain && blinkTicks && p->powerup!=Powerup::cFire)
            visible=blink;
    }
    wardrobe.equip(p,visible);
}

// PlayerModel::update has already evaluated and blended the native tracks.
// Pose only this rig before the renderer computes the skinning matrices.
mw_bl(0x00243E08)
void iceBody(AnimBlendingCalcRatio* blend,SkeletalModelWrapper* body) {
    blend->applyTo(body);
    if(!session){mapBody(blend,body);return;}
    if(session && activeRig && &activeRig->blendCalc==blend) {
        auto* p=PlayerMgr::instance()?PlayerMgr::instance()->getPlayer(0):nullptr;
        if(!p || &p->key!=controls || p->modelMgr.model!=activeRig || !ready(p) || p->getId().getValue()!=owner)return;
        displayForm(p);
        if(!poseReady(*activeRig,body)) {playback.blend.clear();return;}
        wardrobe.fit(*activeRig,*body);
        // Leave the original death animation and its root motion intact.
        if(departing)return;
        auto& rig=*activeRig;
        auto anim=rig.currAnimId;
        unsigned at=playback.phase(anim);
        if((rig.curPowerupId!=Powerup::cFire && form!=outfit::Plain) || rig.curPowerupId==Powerup::cMega) {
            playback.blend.clear();
            return;
        }
        outfit::Stage action=poses::Native;
        if(!scripted && sim.motion.active) {
            poses::apply(sim.motion,rig,*body,form==outfit::Penguin);
            auto& m=sim.motion;
            action=m.throwing()?poses::Throw:m.lifting()?poses::Lift:
                   m.action==Act::Walk?poses::WalkBlock:poses::Hold;
        } else {
            auto pose=outfit::choose(moves,anim,at,scripted,inPipe,airborne);
            action=pose.stage;
            outfit::pose(moves,rig,*body,pose);
        }
        playback.settle(action,rig,*body);
        if(form==outfit::Propeller && clearance.drop>0) {
            int root=rig.boneIdxs[7];
            if(root>=0 && root<22) {
                Mtx34 m;
                body->getBoneLocalTransformMatrix(m,root);
                m.rows[1][3]-=clearance.offset();
                body->setBoneLocalTransformMatrix(root,m);
            }
        }
    }
}

// Gold has separate input checks for starting a throw, chaining another
// before the first animation ends and special movement such as swimming.
mw_bl(0x00268BCC)
mw_bl(0x0049E160)
mw_bl(0x0026C3B4)
bool iceCheckShoot(PlayerKey* keys) {
    if(session && controls==keys) {
        if(scripted || !moves.freeShot())return false;
        if(powered && !sim.canWindUp(shootReady))return false;
    }
    const bool pressed=keys->isPressedShoot();
    if(pressed && session && controls==keys && powered)playback.repeat();
    return pressed;
}

// The original fire cue is dispatched before the projectile spawn.
// Ice instead plays its cast sound once, on a successful shot.
mw_bl(0x002675FC)
void iceFireSound(PlayerObject* player,u32 id,u32 stop) {
    if(session && form!=outfit::Plain && controls==&player->key)return;
    player->playSfx(id,stop);
}

// Keep the native upper-body fire animation and its timing. At hand
// release, replace only this player's fireball in the dedicated spawn call.
mw_bl(0x0026773C)
ActorBase* iceProjectile(CourseActorMgr* mgr,ActorBase::CreateInfo* info) {
    if(session && form!=outfit::Plain && info && info->profileId==ProfileId::FireBallPlayer) {
        shootReady=powered;
        releaseX=info->position.x;releaseY=info->position.y;
        releaseDir=(info->spriteData1&0x10)?-1:1;
        return nullptr;
    }
    if(nativeVolley && info && info->profileId==ProfileId::FireBallPlayer) {
        info->spriteData1=(info->spriteData1&~0xf0u)|(nativeVolley<0?0x10:0);
        info->rotationY=reinterpret_cast<int(*)(int)>(0x003ed088)(nativeVolley<0);
        info->position.x=marker.x+nativeVolley*9;
        info->position.y=marker.y+marker.h*.55f;
    }
    return mgr->create(info);
}

// The added picture panes belong to the local 1P layout. Nothing is cached
// beyond the frame. A different archive can safely omit both pictures.
mw_pre(0x0047D550)
void iceLayout(m2d::EmbedLayoutBase_c* layout) {
    if(!layout || !layout->layout.rootPane)return;
    bool fenced=false;
    auto beforeEdit=[&]() {
        if(!fenced) {dynamicgfx::finishDraws();fenced=true;}
    };
    auto show=[&](nw::lyt::Pane* pane,bool visible) {
        if(!pane || bool(pane->flag&1)==visible)return;
        beforeEdit();
        pane->flag=(pane->flag&~1u)|unsigned(visible);
        layout->isCmdListDirty=true;
    };
    if(layout->layout.layoutSize.x==400.f && ScCourseSelect::instance) {
        if(auto* ice=layout->getPane("MapBoxIce")) {
            const Form f=pocket.stored;
            show(ice,f==outfit::Ice);
            show(layout->getPane("MapBoxPeng"),f==outfit::Penguin);
            show(layout->getPane("MapBoxProp"),f==outfit::Propeller);
            if(f!=outfit::Plain) {
                show(layout->getPane("T_Item_00"),false);
                show(layout->getPane("T_ItemS_00"),false);
            }
        }
        return;
    }
    if(!ScCourse::instance() || layout->layout.layoutSize.x!=320.f)return;
    // Use the native reserve window's own parent, pose and entrance
    // animation. A regular item always gets its own native picture back.
    if(auto* ice=layout->getPane("BoxIce")) {
        Form f=pocket.display();
        show(ice,f==outfit::Ice);
        show(layout->getPane("BoxIceS"),f==outfit::Ice);
        show(layout->getPane("BoxPeng"),f==outfit::Penguin);
        show(layout->getPane("BoxPengS"),f==outfit::Penguin);
        show(layout->getPane("BoxProp"),f==outfit::Propeller);
        show(layout->getPane("BoxPropS"),f==outfit::Propeller);
        show(layout->getPane("P_Item_00"),f==outfit::Plain);
        show(layout->getPane("P_ItemS_00"),f==outfit::Plain);
        return;
    }
    if(!session)return;
    auto* button=layout->getPane("FrostKey");
    if(!button) return;
    auto* grid=layout->getPane("FrostPick");
    if(!grid) return;
    // Keep the GPU draw list and sampler stable. The two pictures live on
    // one resident sheet. Only their positions change on an actual tap.
    const float xb=picker?-480.f:-62.f,xg=picker?-64.f:-480.f;
    if(button->translate.x!=xb || grid->translate.x!=xg) {
        beforeEdit();
        button->translate.x=xb;
        grid->translate.x=xg;
        layout->isCmdListDirty=true;
    }
}

static bool changing(PlayerObject* p) {
    // Gold writes targetPowerup first. The active event may keep flashing
    // the old model even after the logical ID has already caught up.
    return p->targetPowerup!=p->powerup || p->isChangeActive;
}
static bool unsafeToChange(PlayerObject* p) {
    return p->isStatus(PlayerStatus::cPendingDelete) || p->isStatus(PlayerStatus::cStunned) ||
           p->isStatus(PlayerStatus::cStone) || p->isStatus(PlayerStatus::cDisableStateChange);
}
static void selectPower(PlayerObject* p) {
    // Native ButtonRect reads the same touch sample, in 320x240 pixels.
    auto* input=reinterpret_cast<volatile u8*>(0x006A355C);
    const bool down=input[0]!=0;
    const bool press=down && !wasTouched;
    wasTouched=down;
    if(unsafeToChange(p) && !changing(p)) {
        picker=false;choice=0;return;
    }
    if(press) {
        int x=*reinterpret_cast<volatile s16*>(input+10);
        int y=*reinterpret_cast<volatile s16*>(input+12);
        if(picker) {
            picker=false;choice=0;choiceAge=0;
            if(x>=9 && x<183 && y>=115 && y<145) choice=x<96?10:11;
            else if(x>=9 && x<183 && y>=145 && y<235)
                choice=1+(x>=67)+(x>=125)+3*((y>=175)+(y>=205));
        } else if(x>=30 && x<166 && y>=134 && y<170) picker=true;
    }
    if(!choice)return;
    // A single replaceable tap, not a backlog. Never start a second
    // change event or replace a live lift/throw on the same actor.
    if(++choiceAge>150) {choice=0;return;}
    if(changing(p) || pending!=outfit::Plain || pocket.receiving || pocket.writing ||
       sim.motion.locked() || sim.motion.throwing() || !activeRig || activeRig!=p->modelMgr.model)return;
    if(activeRig->curPowerupId==Powerup::cMega && p->powerup!=Powerup::cMega)return;
    int pick=choice;
    choice=0;
    if(pick==9) {
        // Native invincibility, music, model and countdown.
        reinterpret_cast<void(*)(PlayerObject*,int,int)>(0x0027BF4C)(p,0,600);
        return;
    }
    const unsigned char table[8]={2,2,6,1,3,5,4,7};
    if(pick<1 || pick>11)return;
    Powerup target=pick>9?Powerup::cFire:static_cast<Powerup>(table[pick-1]);
    Form next=pick==1?outfit::Ice:pick==10?outfit::Penguin:pick==11?outfit::Propeller:outfit::Plain;
    if(next!=outfit::Plain && next==form && target==p->powerup)return;
    if(target==Powerup::cMega && (!p->modelMgr.model || !p->modelMgr.model->models[4])) return;
    if(next==outfit::Plain && target==p->powerup && !(form!=outfit::Plain && target==Powerup::cFire))
        target=Powerup::cSmall;
    const Powerup prior=p->powerup;
    const auto request=reinterpret_cast<bool(*)(PlayerObject*,Powerup)>(0x00267B68);
    // The Mega shrink event only installs the Small, Mini or Super rig.
    // A direct Mega -> Fire request, for example, leaves a Super body
    // with Fire logic indefinitely. Let the native shrink finish before
    // requesting a different body. The same one-slot queue still handles
    // interruption, replacement, expiry and course cleanup.
    if(prior==Powerup::cMega && target!=Powerup::cSmall &&
       target!=Powerup::cMini && target!=Powerup::cSuper) {
        if(request(p,Powerup::cSuper)) {
            choice=pick;
            choiceAge=0;
        }
        return;
    }
    const bool same=prior==target;
    if(same || request(p,target)) {
        if(target!=Powerup::cSmall && (!same || form!=next))stash(prior,form);
        if(same && target==Powerup::cFire && form!=next && !outfit::suit(next))
            playSfx(next==outfit::Ice?u32(IceGrow):u32(SE_PLY_CHANGE_BIG),p->position,false);
        form=p->powerup==Powerup::cFire?next:outfit::Plain;
        pending=next!=form?next:outfit::Plain;
        powered=outfit::cold(form);
        shootReady=false;
        flower=false;
        game.burst(marker);
    }
}

// The game keeps its normal form IDs. Its item collector calls this same
// function to queue a transformation and update the target powerup.
static bool requestFlower(PlayerObject* p) {
    using Request = bool (*)(PlayerObject*, Powerup);
    return reinterpret_cast<Request>(0x00267B68)(p,Powerup::cFire);
}
mw_pre(0x002637A8)
void iceFrame(PlayerObject* p) {
    if(!p)return;
    if(isPaused) {choice=0;return;}
    if(!PlayerMgr::instance() || PlayerMgr::instance()->numPlayers()!=1 ||
       !ready(p) ||
       !CourseActorMgr::instance() || !TileMgr::instance) {
        if(session) reset();
        return;
    }
    if(session && (owner!=p->getId().getValue() || controls!=&p->key || game.layer!=p->layer)) reset();
    // Lava sets OutOfPlay at the splash, while Gold still draws the same
    // Fire rig for both the recoil and the fall. Keep only its costume
    // active until actor teardown. Never transfer it to the next life.
    if(p->isStatus(PlayerStatus::cOutOfPlay)) {
        if(!session)return;
        if(form==outfit::Plain || !activeRig || activeRig!=p->modelMgr.model) {
            reset();
            return;
        }
        if(!departing) {
            departing=scripted=true;
            picker=shootReady=powered=false;
            choice=0;
            pending=outfit::Plain;
            if(flightView && p->scrollMode==2)p->scrollMode=0;
            flightView=false;
            playback.blend.clear();
            frostrender::clear();
        }
        return;
    }
    // A retry can reuse the actor without going through a map load.
    if(departing)reset();
    ++playback.tick;
    bool wasScripted=scripted;
    inPipe=p->isStatus(PlayerStatus::cInsideDokan);
    scripted=p->isInDemo || inPipe || p->isStatus(PlayerStatus::cStopExecute) ||
             p->isStatus(PlayerStatus::cGoalPoleTouched) || p->isStatus(PlayerStatus::cDemoControl);
    activeRig=p->modelMgr.model;
    airborne=!p->isNowBgCross(BgCross::cFoot);
    clearance.step(session && form==outfit::Propeller,inPipe,scripted,airborne,p->position.y,activeRig && activeRig->isLuigi);
    if(scripted) {
        if(!session)return;
        if(!wasScripted) {
            if(flightView && p->scrollMode==2)p->scrollMode=0;
            flightView=false;
            unsigned angle=moves.rotor;
            moves.reset(form);
            moves.rotor=angle;
            picker=false;choice=0;shootReady=false;channel={};
            frostrender::clear();
            // Leave the carried block in the departing room. Never keep
            // a stale hand target through a pipe or a course-clear demo.
            if(inPipe || p->isInDemo || p->isStatus(PlayerStatus::cGoalPoleTouched)) {
                for(int j=0;j<ice::maxBlocks;j++)
                    if(sim.blocks[j].phase==Phase::Held)sim.finish(game,j,End::Lost);
                sim.motion={};
                for(auto& shot:sim.shots)shot.life=0;
                flakes={};
            }
        }
        // The player is still drawn in pipes and at the pole. Preserve
        // suit proportions without applying a stale landing or swim pose.
        if(activeRig && form==outfit::Propeller) {
            moves.rotor=(moves.rotor+650)&65535;
            wardrobe.rotor(moves.rotor);
        }
        return;
    }
    flakes.tick();
    pocket.tick();
    Form beforeEquip=form;
    if(!session) {
        owner=p->getId().getValue();
        session=true;
        if(stockEnabled())pocket.sync(ScCourse::instance()->getPlayerStateData()->inventoryItems[0]);
        form=p->powerup==Powerup::cFire?retained:outfit::Plain;
        retained=outfit::Plain;beforeEquip=form;
        powered=outfit::cold(form);
        // Standalone compatibility source. Normal builds use the modular
        // player update and the menu has no automatic starter pickups.
        flower=false;
        budFall=0;
        bud={p->position.x+(p->direction==Direction::cLeft?-42:42),p->position.y+1,7,16};
        if(flower && prize::start() && p->position.x>90 && p->position.x<125) {
            for(int j=0;j<2;++j) {
                tryOn[j].box={p->position.x-(j?70.f:36.f),p->position.y,8,18};
                tryOn[j].active=true;
            }
        }
        controls=&p->key;
        lastForm=p->powerup;
    }
    game={p->layer,p->position.z};
    if(pending!=outfit::Plain) {
        if(p->powerup==Powerup::cFire) {form=pending;pending=outfit::Plain;}
        else if(p->targetPowerup!=Powerup::cFire)pending=outfit::Plain;
    }
    if(p->powerup!=Powerup::cFire)form=outfit::Plain;
    powered=outfit::cold(form);
    selectPower(p);
    bool shot=powered && p->powerup==Powerup::cFire && shootReady;
    shootReady=false;
    const auto& hit=p->aCollisionCheck.info;
    Player in={{p->position.x,p->position.y,hit.halfSize.x>0 ? hit.halfSize.x : 6.f,
                hit.halfSize.y>0 ? hit.halfSize.y*2 : 26.f},
               p->direction==Direction::cLeft ? -1 : 1,shot,
               (p->key.buttonsHeld&PlayerKey::BUTTON_RUN)!=0,
               p->isStatus(PlayerStatus::cHipAttackFall) || p->isStatus(PlayerStatus::cHipAttackLand),
               p->powerup!=Powerup::cMini && p->powerup!=Powerup::cMega && !p->isCarry(),
               p->speedX,p->speed.y,p->starTimer!=0 || p->powerup==Powerup::cMega};
    bool waterState=p->isStatus(PlayerStatus::cSwim);
    in.swimming=waterState && !p->isNowBgCross(BgCross::cFoot);
    in.swim=p->isNowBgCross(BgCross::cWaterShallow) || waterState;
    in.air=in.swimming || (!p->isNowBgCross(BgCross::cFoot) && absval(in.vy)>.05f);
    if(p->powerup!=lastForm && (p->powerup==Powerup::cSmall || p->powerup==Powerup::cSuper)) {
        // Let a hit play the normal recoil. Drop the block and stop the
        // action on the frame the native player loses their current form.
        in.canGrab=false;
        if(sim.motion.active)sim.motion={};
    }
    lastForm=p->powerup;
    in.shortForm=p->powerup==Powerup::cSmall;
    if(activeRig) {
        auto id=activeRig->currAnimId;
        in.idle=id==AnimId::cWait_L?-1:id==AnimId::cWait_R?1:0;
    }
    marker=in.body;
    if(flower) {
        // A pipe exit or falling start should never leave a pickup overhead.
        float surface=0;
        const bool wet=game.water(bud,surface) && bud.y<surface;
        budFall=minf(budFall+(wet?.035f:.16f),wet?.85f:2.75f);
        for(float left=budFall;left>0;left-=1) {
            float dy=minf(left,1);
            if(Sim::floorAt(game,bud,-dy)) {budFall=0;break;}
            bud.y-=dy;
        }
        if(game.hostileLiquid(bud) || bud.y<marker.y-310) flower=false;
    }
    if(flower && bud.touches(in.body) && p->powerup!=Powerup::cMega && !changing(p) && !unsafeToChange(p)) {
        const Powerup prior=p->powerup;
        const bool alreadyFire=prior==Powerup::cFire;
        if(alreadyFire || requestFlower(p)) {
            stash(prior,form);
            if(alreadyFire)playSfx(IceGrow,p->position,false);
            powered=alreadyFire;
            form=alreadyFire?outfit::Ice:outfit::Plain;
            pending=alreadyFire?outfit::Plain:outfit::Ice;
            flower=false;
            game.burst(bud);
        }
    }
    for(int j=0;j<2;++j) {
        auto& item=tryOn[j];
        if(!item.active || !item.model || !item.box.touches(in.body) || p->powerup==Powerup::cMega ||
           changing(p) || unsafeToChange(p))continue;
        const Powerup prior=p->powerup;
        const bool ready=prior==Powerup::cFire;
        if(ready || requestFlower(p)) {
            stash(prior,form);
            Form next=j?outfit::Propeller:outfit::Penguin;
            form=ready?next:outfit::Plain;pending=ready?outfit::Plain:next;
            powered=outfit::cold(form);flower=false;
            game.burst(item.box);
            item.active=false;
        }
    }
    if(blinkTicks)--blinkTicks;
    if(beforeEquip!=outfit::Plain && form==outfit::Plain && p->powerup!=Powerup::cFire) {
        blinkTicks=45;
        blink=beforeEquip;
    } else if(p->powerup==Powerup::cFire)blinkTicks=0;
    displayForm(p);
    if(moves.form!=form) moves.reset(form);
    auto now=contact(p);
    moves.update(now);
    wardrobe.rotor(moves.rotor);
    if(moves.event==outfit::Launch && moves.fromGround)
        spawnEffect(BR_Mr_LandSmoke_1,p->position);
    if(moves.event==outfit::DrillHit)
        spawnEffect(BR_Mr_LandSmokeStar_1,p->position);
    suitAudio(p,beforeEquip);
    moves.event=outfit::Quiet;
    if(moves.setX)p->speedX=p->speed.x=moves.x;
    if(moves.setY) {
        float compensation=(moves.flying() || moves.skipping || moves.mode==outfit::Paddle)?
            clamp(-p->accelerationY,0,.34f):0;
        p->speed.y=moves.y+compensation;
    }
    if(moves.flying() && p->scrollMode==0) {p->scrollMode=2;flightView=true;}
    if(!moves.flying() && flightView) {
        if(p->scrollMode==2)p->scrollMode=0;
        flightView=false;
    }
    if(moves.onWater && TileMgr::instance) {
        p->speed.y=clamp((TileMgr::instance->liquidLevel-1.f-p->position.y)*.55f,-1.5f,1.6f)+clamp(-p->accelerationY,0,.34f);
    }
    if(moves.sliding()) {
        in.shoot=false;in.canGrab=false;
        Target foe;
        Box edge={in.body.x+moves.dir*(in.body.r+5.f),in.body.y+1,7,14};
        if(game.target(edge,foe) && (foe.kind==Kind::Walk || foe.kind==Kind::Fly ||
           foe.kind==Kind::Bill || foe.kind==Kind::Swim)) {
            if(auto* a=actor(foe.id)) {
                a->removeCollisionCheck();
                playSfx(SE_EMY_DOWN_SPIN,a->position,false);
            }
            game.defeat(foe);
        }
    }
    if(moves.mode==outfit::Drill)in.pound=true;
    if(!moves.freeShot())in.shoot=false;
    if(moves.volley && !sim.motion.active) {
        if(powered) {
            in.shoot=true;in.facing=moves.volley;
            if(moves.age==15)sim.delay=0;
        } else if(p->powerup==Powerup::cFire || p->powerup==Powerup::cGold) {
            nativeVolley=moves.volley;
            reinterpret_cast<void(*)(PlayerObject*,int)>(0x00267574)(p,0);
            nativeVolley=0;
        }
    }
    // The native fire action spaces consecutive normal throws. Preserve the
    // separate spin timer. Only the actual release can bypass its delay.
    if(shot && in.shoot && !moves.volley) {
        sim.delay=0;
        if(form==outfit::Ice && !in.swimming)
            in.fromHand(releaseX,releaseY,releaseDir);
    }
    int before=sim.delay;
    sim.tick(game,in);
    if(sim.delay>before && powered) {
        playSfx(moves.volley?VolleyCast:Cast,p->position,false);
        Vec3f cast(marker.x+in.facing*9,marker.y+marker.h*.55f,game.z);
        if(moves.mode==outfit::Paddle && activeRig && form==outfit::Penguin) {
            poses::Mixer::Point tip;
            if(playback.blend.flipper(activeRig,playback.tick,tip)) {
                for(auto& ball:sim.shots) if(ball.life==124 && ball.wet && !ball.bounced) {
                    ball.handX=clamp(marker.x+in.facing*(tip.z+2.5f)-ball.body.x,-6.f,6.f);
                    ball.handY=clamp(marker.y+tip.y-ball.body.y-6.5f,-6.f,6.f);
                    cast.x=ball.drawX();cast.y=ball.drawY();
                }
            }
        }
        if(moves.volley || in.swimming)
            flakes.start({cast.x,cast.y-2.f,3.f,4.f},art::Event::Flash);
    }
    frostrender::tick(sim,game.z);
    auto& motion=sim.motion;
    float surface;
    if(waterState && sim.carrying() && game.water(in.body,surface)) {
        const bool blocked=p->isNowBgCross(BgCross::cHead) || p->isNowBgCross(BgCross::cFoot);
        const float depth=surface-in.body.y-in.body.h*.5f;
        p->speed.y=motion.buoyancy(depth,in.vy,blocked,p->key.buttonsPressed&PlayerKey::BUTTON_JUMP);
    } else motion.floating=false;
    if(motion.locked()) p->speedX=p->speed.x=0;
    const bool luigi=activeRig && activeRig->isLuigi;
    if(motion.startLift) {
        if(!in.air)p->speed.y=.3f;
        playSfx((luigi?SE_VOC_LU_MOTIAGE:SE_VOC_MA_MOTIAGE)+liftVoice,p->position,false);
        liftVoice=liftVoice==2?0:liftVoice+1;
        playSfx(LiftChirp,p->position,false);
    }
    if(motion.startThrow) {
        playSfx((luigi?SE_VOC_LU_NAGERU:SE_VOC_MA_NAGERU)+throwVoice,p->position,false);
        throwVoice=(throwVoice+1)&3;
    }
    ++frame;
}

// ScCourse::onDraw. Draw the local atlas in the translucent actor pass.
mw_pre(0x0042B368)
void iceDraw() {
    if(session && !scripted && pocket.flying())prepareGifts();
    if(!session || scripted || (!flower && !sim.busy() && !flakes.active() &&
        !tryOn[0].active && !tryOn[1].active && moves.mode==outfit::Free)) {
        if(draw)draw->swapBuffers();
        return;
    }
    for(int j=0;j<2;++j)if(tryOn[j].active && !tryOn[j].make(j))tryOn[j].active=false;
    if(!draw) {
        auto* mgr=sead::HeapMgr::instance();
        auto* heap=mgr ? mgr->getCurrentHeap() : nullptr;
        if(!heap) return;
        draw=new(renderSpace) SimpleRenderer();
        if(!painter.init(draw,heap)) draw->initialize(heap,96);
        draw->setRenderLayer(SimpleRenderer::RenderLayer::cTranslucent);
    }
    draw->swapBuffers();
    painter.depth=game.z;
    if(painter.data) {
        if(flower && absval(bud.x-marker.x)<224) {
            auto* mgr=sead::HeapMgr::instance();
            if(Renderer::instance() && mgr && nativeBud.make(mgr->getCurrentHeap())) {
                const float k=art::Painter::wave(frame*2);
                painter.put(art::spark,bud.x+8,bud.y+11+2*k,3+1.5f*k,5+1.5f*k,12);
                painter.put(art::spark,bud.x-8,bud.y+6-2*k,3-1.5f*k,5-1.5f*k,12);
            } else painter.bud(bud,frame);
        }
        if(moves.mode!=outfit::Free && activeRig)painter.suit(moves,marker,frame);
        // The projectile and its impact own their particles. Wearing Ice or
        // Penguin alone should never generate a permanent sparkle.
        for(int i=0;i<ice::maxBlocks;i++) if(sim.blocks[i].active() && sim.blocks[i].phase!=Phase::Sinking) {
            if(sim.blocks[i].phase==Phase::Held)painter.depth=game.z+18.f;
            painter.encase(sim.blocks[i],frame,i);
            painter.depth=game.z;
        }
        for(int i=0;i<ice::maxShots;++i) {
            const auto& shot=sim.shots[i];
            if(!shot.life)continue;
            if(!frostrender::live[i].visible())painter.ball(shot,frame);
            else painter.waterTrail(shot,frame);
        }
        for(const auto& f:flakes.ring) painter.spray(f);
    } else {
        // Visible fallback on a heap without GPU access.
        if(flower && absval(bud.x-marker.x)<224) {
            quad(bud.x,bud.y+4,4,8,{.1f,.8f,.2f,1},1);
            quad(bud.x,bud.y+10,16,11,{.1f,.6f,1,1},3);
            quad(bud.x,bud.y+10,9,6,{1,1,1,1},5);
        }
        for(const auto& b:sim.blocks) if(b.active() && b.phase!=Phase::Sinking) {
            const auto& r=b.body;
            quad(r.x,r.y+r.h*.5f,r.r*2,r.h,{.25f,.8f,1,.54f},14);
            quad(r.x,r.top(),r.r*2,1.75f,{.8f,1,1,1},15);
        }
        for(const auto& s:sim.shots)if(s.life) {
            quad(s.drawX(),s.drawY(),9,9,{.2f,.7f,1,1},5);
            quad(s.drawX(),s.drawY(),6,6,{1,1,1,1},6);
        }
    }
    draw->draw();
}

// Detach a platform before its owning actor is destroyed, even off-camera.
// Skip the initial PC-relative literal load. The next instruction saves LR.
mw_pre(0x001C6628)
void iceBeforeDelete(fBase* a) {
    if(!session || !a) return;
    const int id=a->getId().getValue();
    pocket.forget(id);
    if(id==owner) { reset(); return; }
    for(int i=0;i<ice::maxBlocks;++i) {
        auto& b=sim.blocks[i];
        if(b.active() && b.enemy.id==id) {
            if(b.phase==Phase::Held)sim.motion={};
            shells[i].detach(); b={};
        }
    }
}
// onDelete returns Wait while the fade is still counting down. Enter
// once, after the conditional return and before the first native release.
mw_pre(0x0042BC7C)
void iceCourseExit() {
    reset();
    if(draw) { draw->~SimpleRenderer(); painter.clear(); draw=nullptr; }
    for(int i=0;i<2;++i)prize::Item::unload(ResourceMgr::instance,i);
}


// Leave the previous list alone during gameplay and drawing. Finish its
// reads only when a blade actually needs to change, immediately before
// Gold flushes FCRAM and queues the finished frame. Both rotors can
// share one wait. Never retain a raw vertex pointer over a room switch.
mw_bl(0x0013A4B8)
u32 iceCommitGraphics(void* start,u32 bytes) {
    if(wardrobe.spinQueued || prize::spinning) {
        dynamicgfx::finishDraws();
        wardrobe.commitRotor();
        if(prize::spinning) {
            prize::spinning->commitRotor(prize::phase);
            prize::spinning=nullptr;
        }
    }
    return reinterpret_cast<u32(*)(void*,u32)>(0x00542654)(start,bytes);
}

// Scope model translation to actor draw calls. Forward the original once.
mw_bl(0x001C55E8)
fBase::Result iceActorDraw(fBase* a) {
    const int previous=frostpose::drawing;
    if(session && flower && a && a->getId().getValue()==owner && nativeBud.model && Renderer::instance() && absval(bud.x-marker.x)<224) nativeBud.present(bud,game.z);
    if(session && a && a->getId().getValue()==owner && Renderer::instance())
        for(int j=0;j<2;++j)if(tryOn[j].active && absval(tryOn[j].box.x-marker.x)<224)
            tryOn[j].present(j,frame,game.z);
    frostpose::drawing=session ? frostpose::find(sim,a) : -1;
    auto* outer=drawingGift;
    drawingGift=session && a && pocket.flying() && pocket.find(a->getId().getValue())!=outfit::Plain?
                static_cast<ItemBase*>(a):nullptr;
    auto result=reinterpret_cast<fBase::Result(*)(fBase*)>(0x001C701C)(a);
    drawingGift=outer;
    frostpose::drawing=previous;
    return result;
}

mw_pre(0x00429A1C)
void iceMoveModel(Renderer*,SkeletalModelWrapper* wrapper) {
    if(session) frostpose::relocate(sim,wrapper,game.z);
}
