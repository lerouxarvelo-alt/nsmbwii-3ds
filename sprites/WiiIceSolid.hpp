#pragma once

namespace wii_surface {
// A temporary solid owned by the course. This private actor never joins
// the scheduler. Its collision node must be detached before room teardown.
struct Solid {
    alignas(ActorBase) u8 actorBytes[sizeof(ActorBase)];
    alignas(RectCollider) u8 rectBytes[sizeof(RectCollider)];
    ActorBase* anchor;
    RectCollider* collider;

    void clear() {
        if(!collider)return;
        auto* mgr=ActorBgCollisionMgr::instance();
        if(mgr && mgr->activeListContains(*collider))mgr->removeFromList(*collider);
        collider->~RectCollider();collider=nullptr;
        anchor->~ActorBase();anchor=nullptr;
    }
    void move(float x,float y,float z,unsigned layer,float hw,float hh) {
        auto* mgr=ActorBgCollisionMgr::instance();
        if(!mgr)return;
        if(collider) {
            anchor->lastPosition=anchor->position;
            anchor->position=Vec3f(x,y,z);
            collider->execute();
            return;
        }
        // A nested creation must not copy another actor's pending packet.
        auto& packet=*reinterpret_cast<ActorBase::CreateInfo* volatile*>(0x005e2cb8);
        auto* previous=packet;
        packet=nullptr;
        anchor=::new(actorBytes) ActorBase();
        packet=previous;
        anchor->position=anchor->lastPosition=Vec3f(x,y,z);
        anchor->layer=layer;
        collider=::new(rectBytes) RectCollider();
        // Gold uses the second vector as an offset from the turn pivot.
        // setBounds reads the two actual corners from the following fields.
        RectCollider::Info box={Vec2f(0,0),Vec2f(0,0),Vec2f(-hw,hh),Vec2f(hw,-hh),0};
        collider->setup(anchor,box);
        collider->setType(BgCollision::TYPE_SOLID_ICY);
        mgr->addToList(*collider);
    }
};
} // namespace wii_surface
