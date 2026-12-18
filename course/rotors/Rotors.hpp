#pragma once
#include "course/Course.h"
#include "actors/BlockBase.h"
#include "course/TileMgr.h"
#include "player/PlayerMgr.h"
#include "collider/LineCollision.h"
#include "collider/RectCollider.h"
#include "WiiItem.hpp"
#include "DeckContact.hpp"

namespace wii_rotor {
using campaign_item::ItemModel;
struct Asset {const char* key; const char* path; unsigned bytes,vertices;};
struct Point {float x,y;};
struct Definition {
    int kind,x,y,dx,dy,left,right,anchor,layer,spin;
};
}
#include "RotorAssets.hpp"

namespace wii_rotor {
constexpr unsigned tower=0x116, castle=0x118, sky=0x105;
constexpr unsigned deckCount=sizeof(decks)/sizeof(*decks);
constexpr unsigned gearCount=sizeof(gears)/sizeof(*gears);
constexpr unsigned count=gearCount>deckCount?gearCount:deckCount;
constexpr unsigned cubeCount=sizeof(cubes)/sizeof(*cubes);
static_assert(cubeCount<=count, "Rotor state must hold the active stage");
constexpr unsigned maxSides=sizeof(largeRim)/sizeof(*largeRim);

// Only one course is active. Retain all instances until the render fence.
struct State {ItemModel model[4]; unsigned angle;};
static State state[count];

// A crouching rider moving through a one-block tunnel can hand contact
// from a chain to solid ground before reaching the opposite edge. Gold
// discards the lift velocity in that frame. Transfer only the departing
// component, once, then apply normal sliding deceleration inside the gap.
struct Transfer {
    float previous,velocity;
    unsigned frames;
    bool hasPrevious;
    void step(float deckX,bool riding,bool crouched,bool passable,int steering,float& speed) {
        const float dx=hasPrevious?deckX-previous:0;
        previous=deckX;
        hasPrevious=true;
        if(!crouched) {
            frames=0;
            return;
        }
        if(riding) {
            velocity=dx;
            frames=(dx>.35f || dx<-.35f) && dx<4 && dx>-4?20:0;
            return;
        }
        if(!frames || !passable || steering*velocity<0) {
            frames=0;
            return;
        }
        --frames;
        if(velocity>0) {
            if(speed<velocity)speed=velocity;
            velocity-=.055f;
            if(velocity<=0)frames=0;
        } else {
            if(speed>velocity)speed=velocity;
            velocity+=.055f;
            if(velocity>=0)frames=0;
        }
    }
};
static Transfer transfer[deckCount];

static bool solid(unsigned x,unsigned depth) {
    auto bits=TileMgr::instance->getTileBehavior(x,depth,true);
    unsigned mask=(bits>>32)&255;
    return mask==1 || mask==0x11 || mask==0x12;
}
static void dismount(ActorBase* lift) {
    auto& slide=transfer[lift->spriteData3-1];
    auto* m=PlayerMgr::instance();
    auto* p=m && m->numPlayers()==1?m->getPlayer():nullptr;
    if(!p || !TileMgr::instance || p->isInDemo || p->layer!=lift->layer ||
       p->isStatus(PlayerStatus::cOutOfPlay) || p->isStatus(PlayerStatus::cStopExecute) ||
       !p->isNowBgCross(BgCross::cFoot)) {
        slide={};
        return;
    }
    auto* support=p->bgCollisionCheck.getCollisionOwnerFoot();
    auto* carrier=reinterpret_cast<BgCollision*>(reinterpret_cast<u8*>(lift)+0x1038);
    if(support!=carrier && !slide.frames)return;
    const auto buttons=p->key.buttonsHeld;
    bool duck=(buttons&PlayerKey::BUTTON_DOWN) ||
        p->stateMgr.getStateID()==&PlayerObject::StateID_Crouch;
    const unsigned x=unsigned(p->position.x),depth=unsigned(-p->position.y);
    bool tunnel=!support && duck && x<65536 && depth>=22 && depth<65533 &&
        solid(x,depth+2) && solid(x,depth-20) && !solid(x,depth-8);
    int steer=int(bool(buttons&PlayerKey::BUTTON_RIGHT))-int(bool(buttons&PlayerKey::BUTTON_LEFT));
    float speed=p->speedX;
    slide.step(lift->position.x,support==carrier,duck,tunnel,steer,speed);
    if(speed!=p->speedX) {
        p->speed.x=p->speedX=speed;
#ifdef TWIN_DEBUG
        campaign::trace("carry",int(x),int(depth),int(speed*100),slide.frames);
#endif
    }
}

static void fetch(ResourceMgr* resources) {
    const auto level=campaign::levelKey();
    if(level!=tower && level!=castle && level!=sky)return;
    for(unsigned i=0;i<sizeof(art)/sizeof(*art);++i)
        if(level==(i<6?tower:i<8?castle:sky))ItemModel::load(resources,art[i].key,art[i].path);
}
static void clear() {
    for(auto& slide:transfer)slide={};
    for(auto& slot:state) {
        for(auto& item:slot.model)item.clear();
        slot.angle=0;
    }
}
static void unload(ResourceMgr* resources) {
    for(const auto& item:art)ItemModel::release(resources,item.key);
}
static const Definition* lookup(ActorBase* actor) {
    // USA Gold's resizable, controller-driven checkered platform.
    if(!actor || *reinterpret_cast<const u32*>(actor)!=0x005b6700u ||
       (actor->spriteData2>>16)!=tag)return nullptr;
    auto* stage=StageInfo::instance();
    if(!stage || stage->area)return nullptr;
    const unsigned slot=actor->spriteData3-1u;
    const auto level=campaign::levelKey();
    if(level==tower && slot<deckCount)return &decks[slot];
    if(level==castle && slot<gearCount)return &gears[slot];
    if(level==sky && slot<cubeCount)return &cubes[slot];
    return nullptr;
}

// The Gold line is installed in the original checkered platform's
// collider storage. Use its exact transformed endpoints for the active
// frame and the preceding one. No actor pointer outlives the query.
static Segment segment(const BasicRideLine& line,float x,float y) {
    static_assert(sizeof(Segment)==sizeof(Ride2Point),"Unexpected ride-line layout");
    Segment ends;
    copyBytes(&ends,&line.ride2Point,sizeof(ends));
    ends.translate(x,y);
    return ends;
}

static CourseActorMgr* towerActors() {
    if(campaign::levelKey()!=tower)return nullptr;
    auto* info=StageInfo::instance();
    return info && !info->mode && !info->area ? CourseActorMgr::instance() : nullptr;
}

template<class Visitor> static void visitDecks(CourseActorMgr* mgr,unsigned layer,
                                              const ice::Box& box,Visitor visit) {
    unsigned seen=0;
    const auto kind=ProfileId::RotBlockChecker;
    for(auto* a=mgr->searchByProfileId(kind);a && seen<deckCount;
        a=mgr->searchByProfileId(kind,a)) {
        ++seen;
        if(!a->isActorActive() || !a->doExecute || a->isDeleteRequested() ||
           a->deleteLater || a->layer!=layer ||
           ice::absval(a->position.x-box.x)>box.r+64 ||
           ice::absval(a->position.y-box.y)>64)continue;
        auto* def=lookup(a);
        if(!def || def->kind>=2)continue;
        auto* body=reinterpret_cast<BgCollision*>(reinterpret_cast<u8*>(a)+0x1038);
        if(body->getOwner()!=a || body->isInactive())continue;
        auto& follow=body->getFollowArg();
        if(follow.positionPtr!=&a->position || follow.prevPositionPtr!=&a->lastPosition)continue;
        // The first ride line of each original buffer survives placement
        // construction. These are the same two buffers passed to deck().
        const auto* storage=reinterpret_cast<const u8*>(body);
        auto* current=reinterpret_cast<const BasicRideLine*>(storage+0x170);
        auto* previous=current+4;
        const auto before=segment(*previous,body->getPosPrevX(),body->getPosPrevY());
        const auto after=segment(*current,body->getPosX(),body->getPosY());
        visit(before,after);
    }
}

template<class World>
static int support(World& w,ice::Block& b,float drop) {
    auto* mgr=towerActors();
    if(!mgr)return 0;
    Contact contact{};
    visitDecks(mgr,w.layer,b.body,[&](const Segment& prev,const Segment& now){
        contact.test(prev,now,b,drop);
    });
    return contact.resolve(w,b);
}

static int shotContact(unsigned layer,ice::Shot& s,const ice::Player& p) {
    auto* mgr=towerActors();
    if(!mgr)return 0;
    ShotContact hit{s,p.body.x};
    visitDecks(mgr,layer,s.body,[&](const Segment& prev,const Segment& now){
        hit.deck(prev,now);
    });
    // Both rotation-controlled question blocks in the first tower keep
    // the same rectangular collider when used. Read its live, rotated
    // sides. Never run block callbacks or hold a pointer between ticks.
    struct BlockField : BlockBase {
        static auto shape() {return &BlockField::bgCollision;}
    };
    const auto kind=ProfileId::ActorBlockHatenaAngle;
    unsigned seen=0;
    for(auto* a=mgr->searchByProfileId(kind);a && seen<2;a=mgr->searchByProfileId(kind,a)) {
        ++seen;
        if(!a->movementId || !a->isActorActive() || !a->doExecute || a->isDeleteRequested() ||
           a->deleteLater || a->layer!=layer || ice::absval(a->position.x-s.body.x)>64 ||
           ice::absval(a->position.y-s.body.y)>64)continue;
        auto& body=static_cast<BlockBase*>(a)->*BlockField::shape();
        const auto& follow=body.getFollowArg();
        if(body.getOwner()!=a || body.isInactive() || follow.positionPtr!=&a->position ||
           follow.prevPositionPtr!=&a->lastPosition)continue;
        for(int edge=0;edge<4;++edge)
            hit.edge(segment(body.rideLinePrevArray[edge],body.getPosPrevX(),body.getPosPrevY()),
                     segment(body.rideLineArray[edge],body.getPosX(),body.getPosY()));
    }
    return hit.resolve();
}

// RectCollider and the smaller open LineCollision share the base
// used by Gold's moving platform code. This hook runs before the body
// enters the manager. Use the existing, initialized embedded line
// storage past the LineCollision thickness field.
static void deck(RectCollider* body,ActorBase* actor,
                 const RectCollider::Info& info,const Definition& def) {
    auto* points=body->pointArray+1;
    auto* line=body->rideLineArray;
    auto* prev=body->rideLinePrevArray;
    const float half=def.kind==0?34.f:50.f;
    Vec2f ends[2]={Vec2f(-half,0),Vec2f(half,0)};
    auto* ride=new(body) LineCollision(1,points,line,prev);
    LineCollision::Info shape{info.centerOffset,info.halfSize,ends,Angle(info.rotation)};
    ride->setup(actor,shape);
}

// Each gear owns its current and previous ride lines. Gold computes
// rider displacement, blocking and pinches from the moving outline.
struct Rim {
    Vec2f points[maxSides];
    BasicRideLine current[maxSides], previous[maxSides];
};
alignas(Rim) static u8 rimData[gearCount][sizeof(Rim)];
static void gear(RectCollider* body,ActorBase* actor,
                 const RectCollider::Info& info,const Definition& def) {
    const bool large=def.kind==3;
    const Point* source=large?largeRim:smallRim;
    const unsigned sides=large?maxSides:sizeof(smallRim)/sizeof(*smallRim);
    auto* rim=new(rimData[actor->spriteData3-1]) Rim;
    Vec2f initial[maxSides];
    for(unsigned i=0;i<sides;++i) {
        initial[i]=Vec2f(source[i].x,source[i].y);
        rim->current[i].bgCheckData=body->rideLineArray[0].bgCheckData;
        rim->previous[i].bgCheckData=body->rideLinePrevArray[0].bgCheckData;
    }
    auto* loop=new(body) LoopRideLineBgCollision(sides,rim->points,rim->current,rim->previous);
    LoopRideLineBgCollision::Info shape{info.centerOffset,info.halfSize,initial,info.rotation};
    loop->setup(actor,shape);
}
static bool prepare(ItemModel& item,unsigned index) {
    const auto& a=art[index];
    return item.prepare(a.key,a.bytes,a.vertices);
}
static void submit(ItemModel& model,float x,float y,float z,float ux,float uy,float vx,float vy) {
    Mtx34 m;
    m.rows[0][0]=ux;m.rows[0][1]=vx;m.rows[0][2]=0;m.rows[0][3]=x;
    m.rows[1][0]=uy;m.rows[1][1]=vy;m.rows[1][2]=0;m.rows[1][3]=y;
    m.rows[2][0]=0;m.rows[2][1]=0;m.rows[2][2]=1;m.rows[2][3]=z;
    // Remove the stock animated flower shell's 1.15 scale.
    model.submit(m,1.f/1.15f);
}
static bool draw(ActorBase* actor,const Definition& def) {
    if(!Renderer::instance())return false;
    auto& models=state[actor->spriteData3-1].model;
    bool lift=def.kind<2;
    if(!prepare(models[0],lift?def.kind:def.kind+4))return false;
    if(lift && (!prepare(models[1],3+def.left) || !prepare(models[2],3+def.right) ||
                (def.anchor && !prepare(models[3],2))))return false;
    float s,c;
    reinterpret_cast<void(*)(float*,float*,u32)>(0x0011de48)(&s,&c,actor->rotation.z);
    const float x=actor->position.x,y=actor->position.y;
    const float z=def.kind>=4?0.f:lift?(def.layer?16.f:28.f):20.f-def.layer*10.f;
    submit(models[0],x,y,z,c,s,-s,c);
    if(!lift)return true;
    const float ax=def.x+def.dx,ay=-def.y+def.dy;
    if(def.anchor)submit(models[3],ax,ay-6,9.f,1,0,0,1);
    for(int i=0;i<2;++i) {
        const float offset=(i?1.f:-1.f)*(def.kind==0?28.f:44.f);
        const float bx=x+c*offset-s*6.f,by=y+s*offset+c*6.f;
        const float dx=ax-bx,dy=ay-by;
        const float length2=dx*dx+dy*dy;
        if(length2<1.f)continue;
        const float unit=1.f/__builtin_sqrtf(length2);
        const int which=i?def.right:def.left;
        const float span=which==0?112.f:(which==1?184.f:264.f);
        submit(models[1+i],bx,by,7.f,dx/span,dy/span,-dy*unit,dx*unit);
    }
    return true;
}
} // namespace wii_rotor

mw_bl(0x00281fb4)
void twinRotorSetup(RectCollider* body,ActorBase* owner,const RectCollider::Info* info) {
    auto* def=wii_rotor::lookup(owner);
    // The 80x80 and 240x240 mushroom cubes use Gold's complete
    // rotating rectangle, including all four side and corner contacts.
    if(!def || def->kind>=4 || reinterpret_cast<u8*>(body)!=reinterpret_cast<u8*>(owner)+0x1038)
        return body->setup(owner,*info);
    wii_rotor::state[owner->spriteData3-1].angle=0;
    if(def->kind<2) {
        wii_rotor::transfer[owner->spriteData3-1]={};
        wii_rotor::deck(body,owner,*info,*def);
    }
    else wii_rotor::gear(body,owner,*info,*def);
#ifdef TWIN_DEBUG
    campaign::trace("rotor",owner->spriteData3,def->x,def->y,def->kind);
#endif
}

mw_bl(0x003f6464)
void twinRotorUpdate(void* machine) {
    auto* owner=reinterpret_cast<ActorBase*>(static_cast<u8*>(machine)-0xfd8);
    auto* def=wii_rotor::lookup(owner);
    if(def && def->kind>=2 && def->kind<4) {
        // Wii gears always turn on their own axle. Linked gears read
        // the controller angle but do not orbit its centre.
        owner->position.x=def->x;
        owner->position.y=-def->y;
        if(def->spin) {
            auto& angle=wii_rotor::state[owner->spriteData3-1].angle;
            angle+=unsigned(def->spin)<<16;
            owner->rotation.z=angle;
        }
    }
    reinterpret_cast<void(*)(void*)>(0x001387b0)(machine);
    if(def && def->kind<2)wii_rotor::dismount(owner);
}

mw_bl(0x002f4a20)
void twinRotorDraw(void* renderer) {
    auto* actor=reinterpret_cast<ActorBase*>(static_cast<u8*>(renderer)-0x12a8);
    auto* def=wii_rotor::lookup(actor);
    if(def){wii_rotor::draw(actor,*def);return;}
    reinterpret_cast<void(*)(void*)>(0x0023f278)(renderer);
}
