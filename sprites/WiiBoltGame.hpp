#pragma once
#include "WiiBolt.hpp"
#include "WiiCoinData.hpp"
#include "WiiItem.hpp"
#include "collider/LineCollision.h"

namespace wii_bolts {
struct Mesh {
    const char *name,*path;
    unsigned bytes,count;
};
}
#include "WiiBoltData.hpp"

namespace wii_bolts {
using campaign_item::RigidModel;
using wii_coins::bolts;
static constexpr unsigned key=0x0105;
static_assert(sizeof(bolts)/sizeof(Bolt)==4,"Expected two linked mushroom pairs");
static_assert(sizeof(meshes)/sizeof(Mesh)==3,"Expected cap, threaded stem and screw");

static void fetch(ResourceMgr* mgr) {
    if(campaign::levelKey()==key)
        for(auto& m:meshes)RigidModel::load(mgr,m.name,m.path);
}
static void unload(ResourceMgr* mgr) {
    for(auto& m:meshes)RigidModel::release(mgr,m.name);
}

// A one-way surface with the same endpoint bevels as a Wii cap. Plane
// storage stays in the stage object. No Gold lift actor is repurposed.
template<unsigned Count> struct Surface {
    // Use the native LineCollision vtable. Gold provides no C++ runtime
    // guard for constructing a derived RTTI singleton in a loaded module.
    alignas(LineCollision) unsigned char mem[sizeof(LineCollision)];
    alignas(Vec2f) unsigned char rawPoints[sizeof(Vec2f)*(Count+1)];
    alignas(BasicRideLine) unsigned char rawEdges[sizeof(BasicRideLine)*Count*2];
    LineCollision* line;
    void attach(ActorBase* owner,Vec2f* points,ActorBgCollisionMgr* mgr) {
        auto* xy=reinterpret_cast<Vec2f*>(rawPoints);
        auto* edges=reinterpret_cast<BasicRideLine*>(rawEdges);
        for(unsigned i=0;i<=Count;++i)::new(xy+i) Vec2f(0,0);
        for(unsigned i=0;i<2*Count;++i)::new(edges+i) BasicRideLine();
        line=::new(mem) LineCollision(Count,xy,edges,edges+Count);
        LineCollision::Info info{};
        info.position=Vec2f(0,0);
        info.centerOffset=Vec2f(0,0);
        info.points=points;
        info.rotation=Angle(0);
        line->setup(owner,info);
        line->setType(BgCollision::TYPE_SOLID);
        mgr->addToList(*line);
    }
    void detach() {
        if(!line)return;
        auto* mgr=ActorBgCollisionMgr::instance();
        if(mgr && mgr->activeListContains(*line))mgr->removeFromList(*line);
        // Invoke the non-deleting destructor used for Gold's embedded
        // lines. The two buffers belong to this object.
        reinterpret_cast<void(*)(LineCollision*)>(0x0044cfcc)(line);
        line=nullptr;
    }
};

struct Body {
    alignas(ActorBase) unsigned char mem[sizeof(ActorBase)];
    ActorBase* owner;
    Surface<3> cap;
    Surface<1> screw;
    RigidModel model[3];
    void detach() {
        if(!owner)return;
        cap.detach();
        screw.detach();
        owner->~ActorBase();
        owner=nullptr;
    }
    void clear() {
        detach();
        for(auto& m:model)m.clear();
    }
    void move(const Bolt& b,const Motion& motion) {
        auto* mgr=ActorBgCollisionMgr::instance();
        if(!mgr)return;
        Vec3f point(center(b),motion.top(b),0);
        if(!owner) {
            auto& packet=*reinterpret_cast<ActorBase::CreateInfo* volatile*>(0x005e2cb8);
            auto* original=packet;
            packet=nullptr;
            owner=::new(mem) ActorBase();
            packet=original;
            owner->layer=0;
            owner->position=owner->lastPosition=point;
            // The two shoulder lines extend 14 units at +/-0x2800.
            constexpr float run=14*.55557023f, drop=14*.83146961f;
            Vec2f top[]={{-48-run,-drop},{-48,0},{48,0},{48+run,-drop}};
            cap.attach(owner,top,mgr);
            if(b.driver) {
                Vec2f head[]={{-16,16},{16,16}};
                screw.attach(owner,head,mgr);
            }
        }
        owner->lastPosition=owner->position;
        owner->position=point;
        cap.line->execute();
        if(screw.line)screw.line->execute();
    }
    void draw(const Bolt& b,const Motion& motion,float z) {
        if(!owner || !Renderer::instance())return;
        const unsigned parts=b.driver?3:2;
        for(unsigned i=0;i<parts;++i) {
            auto& spec=meshes[i];
            if(!model[i].prepare(spec.name,spec.bytes,spec.count))return;
        }
        const unsigned a=unsigned(sign(b)*motion.angle);
        for(unsigned i=0;i<parts;++i) {
            // Wii cap, stem and head have separate pivots. Only the stem
            // and screw rotate, with the stem's x2 rest scale in its mesh.
            const unsigned theta=i?a:0;
            const float s=wii_coins::sine(theta),c=wii_coins::sine(theta+0x4000);
            float y=motion.top(b)+(i==0?-16.f:i==1?-32.f:0.f);
            Mtx34 tr;
            tr.rows[0][0]=c; tr.rows[0][1]=0;tr.rows[0][2]=s;tr.rows[0][3]=center(b);
            tr.rows[1][0]=0; tr.rows[1][1]=1;tr.rows[1][2]=0;tr.rows[1][3]=y;
            tr.rows[2][0]=-s;tr.rows[2][1]=0;tr.rows[2][2]=c;tr.rows[2][3]=z-(i==2?8:0);
            model[i].submit(tr);
        }
    }
};

static struct {
    Body bodies[4];
    Motion motion[4];
    Spin spin;
    unsigned grip;
    bool active,turning;
} scene;

static void clear() {
    for(auto& b:scene.bodies)b.clear();
    for(auto& m:scene.motion)m={};
    scene.spin={};
    scene.active=scene.turning=false;
    scene.grip=0;
}
static float coin(unsigned groupId) {
    if(scene.active)for(unsigned n=0;n<4;++n) {
        const auto& b=bolts[n];
        // Wii actor 147 mode 6 follows profile 504, the partner, and
        // applies its current minus original Y to the authored coin.
        if(!b.driver && group(b)==groupId)return scene.motion[n].delta(b);
    }
    return 0;
}
static bool onScrew(PlayerObject* p,unsigned n) {
    const auto& b=bolts[n];
    if(!b.driver || !scene.bodies[n].owner || p->layer!=0)return false;
    float x=p->position.x-center(b);
    float y=p->position.y-scene.motion[n].top(b)-16.f;
    return x>=-17 && x<=17 && y>=-4 && y<=5 && p->speed.y<=1.5f;
}
static void release(outfit::Moves& m) {
    if(scene.spin.left || scene.turning) {
        scene.spin.cancel();
        scene.turning=false;
        m.change(outfit::Free);
        m.event=outfit::Quiet;
    }
}
static bool controlsFor(PlayerKey* keys,PlayerObject* p,const outfit::Contact& c,outfit::Moves& m) {
    if(!scene.active)return false;
    if(c.blocked || c.wet || (keys->buttonsPressed&PlayerKey::BUTTON_JUMP)) {
        release(m);return false;
    }
    bool action=(keys->buttonsPressed&PlayerKey::BUTTON_ACTION)!=0;
    if(!scene.spin.left) {
        release(m);
        if(!action || !c.floor)return false;
        unsigned n=0;
        while(n<4 && !onScrew(p,n))++n;
        if(n==4)return false;
        scene.grip=n;
    } else if(!onScrew(p,scene.grip)) {
        release(m);return false;
    }
    const bool beginning=!scene.spin.left;
    scene.spin.start(action);
    scene.turning=true;
    m.change(outfit::Free);
    m.held=keys->buttonsHeld;
    m.pressed=keys->buttonsPressed;
    m.event=beginning?outfit::SpinStart:outfit::Quiet;
    m.dir=c.facing;
    // The bolt spin has no takeoff. Gold receives a normal jump when
    // the player next presses jump, even in the middle of a spin.
    const unsigned block=PlayerKey::BUTTON_ACTION|PlayerKey::BUTTON_LEFT|
                         PlayerKey::BUTTON_RIGHT|PlayerKey::BUTTON_DOWN;
    keys->buttonsHeld&=~block;
    keys->buttonsPressed&=~block;
    p->speedX=p->speed.x=p->speed.y=0;
    return true;
}
static void tick(PlayerObject* p) {
    auto* info=StageInfo::instance();
    if(campaign::levelKey()!=key || !info || info->area || info->zone) {
        if(scene.active)clear();
        return;
    }
    scene.active=true;
    if(scene.turning && scene.spin.left && !onScrew(p,scene.grip))release(moves);
    const bool spin=scene.turning && scene.spin.left;
    unsigned link=spin?group(bolts[scene.grip]):0;
    auto* camera=BgScrollMgr::instance();
    for(unsigned n=0;n<4;++n) {
        auto& body=scene.bodies[n];
        const auto& b=bolts[n];
        auto& motion=scene.motion[n];
        motion.advance(b,spin && group(b)==link);
        float gap=center(b)-(camera?camera->screenCenterX:p->position.x);
        float range=camera?camera->screenWidth*.5f+144.f:400.f;
        if(gap<-range || gap>range) {body.detach();continue;}
        body.move(b,motion);
#if TWIN_AMBIENT && WII_BOLT_SOUND
        if(b.driver && motion.sounding && body.owner)
            playSfxWhileCalled(motion.phase==Motion::Returning?wii_ambient::BoltReturn:wii_ambient::BoltMove,
                               p->getId(),body.owner->position);
#endif
#if TWIN_BOLT_TRACE
        if(b.driver && ((frame&15u)==0 || (spin && !scene.spin.age)))
            campaign::trace("bolt",n,int(motion.distance*10),int(p->position.x),int(-p->position.y));
#endif
    }
    if(spin) {
        const auto& b=bolts[scene.grip];
        p->position.x=Spin::centerStep(p->position.x,center(b));
        scene.spin.tick();
    }
}
static void pose(PlayerObject* p,outfit::Moves& m) {
    if(!scene.active || !scene.turning)return;
    auto& spin=scene.spin;
    if(!spin.left){release(m);return;}
    m.mode=outfit::Spin;m.age=spin.age;m.rate=8192;m.turn=spin.turn;
    m.fromGround=true;m.offGround=false;
    m.setX=m.setY=false;
    m.volley=spin.volley()?(spin.left==21?m.dir:-m.dir):0;
    p->speedX=p->speed.x=p->speed.y=0;
}
static void draw(bool active,float z) {
    if(!active || !scene.active)return;
    for(unsigned n=0;n<4;++n)
        scene.bodies[n].draw(bolts[n],scene.motion[n],z-90.f);
}
} // namespace wii_bolts
