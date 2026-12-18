#pragma once
#if TWIN_RESCUE && TWIN_PATROL_GOOMBA
namespace patrol_goomba {static void fitIce(ActorBase*,ice::Target&);}
#endif
mw_pre(0x001B0568)
void iceStreamLocation(Resource* resource) {
    dynamicgfx::prepare(resource);
}

#if TWIN_CRYSTALS
namespace wii_crystals {
static ice::Tile sample(float x,float y);
template<class World> static int support(World&,ice::Block&,float);
}
#endif
#if TWIN_ROTORS
namespace wii_rotor {
static int shotContact(unsigned,ice::Shot&,const ice::Player&);
template<class World> static int support(World&,ice::Block&,float);
}
#endif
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
#if TWIN_ROTORS
    int shotContact(Shot& s,const Player& p) const {
        return wii_rotor::shotContact(layer,s,p);
    }
#endif
#if TWIN_CRYSTALS || TWIN_RAIL_CARGO || TWIN_ROTORS
    int support(Block& b,float drop) {
        int result=0;
#if TWIN_CRYSTALS
        result=wii_crystals::support(*this,b,drop);
#endif
#if TWIN_ROTORS
        if(!result)result=wii_rotor::support(*this,b,drop);
#endif
#if TWIN_RAIL_CARGO
        if(!result)result=wii_cargo::support(*this,b,drop);
#endif
        return result;
    }
#endif
    unsigned layer;
    float z;
    Tile tile(float x,float y) const {
#if TWIN_CRYSTALS
        if(!layer) {
            auto material=wii_crystals::sample(x,y);
            if(material!=Tile::Air)return material;
        }
#endif
        if(x<0 || x>=65535 || y>0 || y<=-65535 || !TileMgr::instance) return Tile::Air;
        const u64 bits=TileMgr::instance->getTileBehavior((u32)x,(u32)-y,true);
        return sampleTile(bits,x,-y);
    }
#if TWIN_WATER_BALLS
    bool water(const Box& object,float& y) const {
        if(wii_bubbles::query(object.x,object.y,&y))return true;
#else
    bool water(const Box&,float& y) const {
#endif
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
#if TWIN_RESCUE && TWIN_PATROL_GOOMBA
            if(a->profileId==ProfileId::Kuribo)patrol_goomba::fitIce(a,out);
#endif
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
#if TWIN_SEA_ENEMIES
        if(a->profileId==ProfileId::Unira && wii_sea::owns(a,wii_sea::Urchin)) {
            sim.blocks[i].slowSink=true;
            wii_sea::settle(a,false);
        }
#endif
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
#if TWIN_SEA_ENEMIES
            if(b.slowSink && b.phase==Phase::Sinking && session && !departing &&
               wii_sea::owns(a,wii_sea::Urchin) && Sim::floorAt(*this,b.body,b.dy))
                wii_sea::settle(a,true);
#endif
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
static QuadStorage effectBuffers;
static art::Painter painter;
static unsigned frame;
#if TWIN_CUBES
#if TWIN_POW_BLOCKS
} // Game adapter
#include "WiiProp.hpp"
#include "WiiPowGame.hpp"
namespace {
#endif
#include "WiiCubeGame.hpp"
static CubeGame game;
#else
static Game game;
#endif
}

#if TWIN_GUIDE_RAILS
#include "WiiGuide.hpp"
#endif
#if TWIN_ROTORS
#include "Rotors.hpp"
#endif
#if TWIN_SECRETS
#include "Secrets.hpp"
#endif
#if TWIN_SWITCH_BEAT
#include "SwitchBeat.hpp"
#endif
#if TWIN_SIGNS
#include "WiiSignGame.hpp"
#endif
#if TWIN_WAKAME
#include "WiiWakameGame.hpp"
#endif
#if TWIN_FLORA
#include "WiiFloraGame.hpp"
#endif
#if TWIN_WATER_ART
#include "WiiWaterArtGame.hpp"
#endif
#if TWIN_BUSHES
#include "WiiBushGame.hpp"
#endif
#if TWIN_ROLLING_HILLS
#include "WiiHillGame.hpp"
#endif
#if TWIN_COIN_MOTION
#if TWIN_BOLT_MUSHROOMS
#include "WiiBoltGame.hpp"
#if TWIN_CAPS
#include "WiiCapsGame.hpp"
#endif
#endif
#include "WiiCoinGame.hpp"
#endif
#if TWIN_ICICLES
#include "WiiIcicleGame.hpp"
#endif
#if TWIN_FLOES
#include "WiiFloeGame.hpp"
#endif
#if TWIN_ICE_SNAKE
#include "WiiIceSnakeGame.hpp"
#endif
#if TWIN_CRYSTALS
#include "WiiCrystalGame.hpp"
#if TWIN_CRYSTAL_POW
#include "WiiCrystalPow.hpp"
#endif
#endif
#if TWIN_BEAMS
#include "WiiBeamGame.hpp"
#endif
#if TWIN_PIPE_HILLS
#include "WiiBurrowGame.hpp"
#endif
#if TWIN_CLAMPY
#include "WiiClampGame.hpp"
#endif
