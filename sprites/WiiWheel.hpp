#pragma once
#include "collider/ActorEllipseBgCollision.h"

// Shared by the regular and pipe-bearing Wii hills. Offsets refer to the
// center of the circle in native world coordinates. Angles use 16-bit turns.
namespace wii_wheel {
struct Wheel {
    alignas(ActorBase) unsigned char base[sizeof(ActorBase)];
    alignas(ActorEllipseBgCollision) unsigned char shape[sizeof(ActorEllipseBgCollision)];
    ActorBase* owner;
    ActorEllipseBgCollision* ellipse;

    bool attach(const Vec3f& center, float radius, unsigned layer, unsigned turn=0) {
        if(ellipse)return true;
        auto* mgr=ActorBgCollisionMgr::instance();
        if(!mgr || radius<=0)return false;
        // The pending create packet belongs to the last native actor.
        auto& packet=*reinterpret_cast<ActorBase::CreateInfo* volatile*>(0x005e2cb8);
        auto* original=packet;
        packet=nullptr;
        owner=::new(base) ActorBase();
        packet=original;
        owner->position=owner->lastPosition=center;
        owner->layer=layer;
        ActorEllipseBgCollision::Info info{};
        info.positionOffset=Vec2f(0,0);
        info.radius=radius;
        // Gold reads the last word at 0x222b0c as an integer angle, despite
        // the public headers declaring it float. Seed the starting pose.
        union Rotation {unsigned raw;float asFloat;};
        Rotation angle={turn<<16};
        info.rotation=angle.asFloat;
        ellipse=::new(shape) ActorEllipseBgCollision();
        ellipse->setup(owner,info);
        ellipse->setType(BgCollision::TYPE_SOLID);
        mgr->addToList(*ellipse);
        return true;
    }
    void tick(unsigned turn) {
        if(!ellipse)return;
        // Native execute rotates the displacement for every contact. Leave
        // flags 0xF4 clear, since bits 0/1 discard X/Y motion respectively.
        ellipse->setAngle(Angle(int(turn<<16)));
        ellipse->execute();
    }
    void detach() {
        if(!ellipse)return;
        auto* mgr=ActorBgCollisionMgr::instance();
        if(mgr && mgr->activeListContains(*ellipse))mgr->removeFromList(*ellipse);
        // Gold's ellipse vtable leaves both destructor entries null. The
        // derived fields are only vectors and scalars. Destroy the embedded
        // base directly, as the native embedded owner does on teardown.
        ellipse->BgCollision::~BgCollision();
        ellipse=nullptr;
        owner->~ActorBase();
        owner=nullptr;
    }
};
} // namespace wii_wheel
