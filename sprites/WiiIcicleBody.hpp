#pragma once
#include "WiiIcicle.hpp"

namespace wii_icicle {
// 11818..119d8: a 56-pixel ride surface, 12-pixel neck and two
// converging sides. Gold takes a clockwise point loop in world space.
// The four edges share the pivot 64 units down from the root.
struct Body {
    alignas(ActorBase) u8 actorStorage[sizeof(ActorBase)];
    alignas(RectCollider) u8 storage[sizeof(RectCollider)];
    ActorBase* actor;
    RectCollider* solid;
    unsigned x;
    bool current;

    void clear() {
        if(!solid)return;
        auto* mgr=ActorBgCollisionMgr::instance();
        if(mgr && mgr->activeListContains(*solid))mgr->removeFromList(*solid);
        solid->~RectCollider();solid=nullptr;
        actor->~ActorBase();actor=nullptr;
        x=0;
    }

    void attach(const Point& point,const Motion& state,float z,unsigned layer) {
        auto* mgr=ActorBgCollisionMgr::instance();
        if(!mgr)return;
        current=true;
        float px=point.x+state.shake();
        float py=-float(point.y)-state.offset-64;
        const int angle=int(state.turn)*65536;
        if(solid) {
            actor->lastPosition=actor->position;
            actor->position=Vec3f(px,py,z);
            solid->setAngle(angle);
            solid->execute();
            return;
        }
        // Protect the private owner from the actor manager's unrelated
        // live creation packet. Neither object enters the process list.
        auto& packet=*reinterpret_cast<ActorBase::CreateInfo* volatile*>(0x005e2cb8);
        auto* prior=packet;
        packet=nullptr;
        actor=::new(actorStorage) ActorBase();
        packet=prior;
        actor->position=actor->lastPosition=Vec3f(px,py,z);
        actor->layer=layer;
        solid=::new(storage) RectCollider();
        Vec2f points[4]={Vec2f(-28,64),Vec2f(28,64),Vec2f(6,0),Vec2f(-6,0)};
        // The second vector is the pivot offset, written to +0xAC at
        // 0x322068. The actor is already centered at the base of this
        // trapezoid, so both the ride surface and model turn about (0,0).
        LoopRideLineBgCollision::Info info={Vec2f(0,0),Vec2f(0,0),points,angle};
        // 0x32208c..d8 copies the four points into the object's own array.
        solid->LoopRideLineBgCollision::setup(actor,info);
        solid->setType(BgCollision::TYPE_SOLID_ICY);
        mgr->addToList(*solid);
        x=point.x;
    }
};
static Body bodies[6];
static void collide(const Point& p,const Motion& s,float z,unsigned layer) {
    Body* free=nullptr;
    for(auto& body:bodies) {
        if(body.x==p.x){body.attach(p,s,z,layer);return;}
        if(!body.x && !free)free=&body;
    }
    if(free)free->attach(p,s,z,layer);
}

// Rotate the animation about the same pivot as the physical shape.
// The shake and tilt are separate from the authored local clip.
static float sinPhase(int angle) {
    unsigned a=unsigned(angle)&65535;
    unsigned u=a&16383;
    if(a&16384)u=16384-u;
    float x=u*(1.5707963268f/16384), q=x*x;
    float v=x*(1+q*(-.166666667f+q*(.008333333f+q*(-.0001984127f+q*.0000027557f))));
    return a&32768?-v:v;
}
static void rotate(Mtx34& matrix,int turn) {
    if(!turn)return;
    const float s=sinPhase(turn), c=sinPhase(turn+16384);
    matrix.rows[1][3]+=64;
    for(unsigned j=0;j<4;++j) {
        const float x=matrix.rows[0][j],y=matrix.rows[1][j];
        matrix.rows[0][j]=x*c-y*s;
        matrix.rows[1][j]=x*s+y*c;
    }
    matrix.rows[1][3]-=64;
}
} // namespace wii_icicle
