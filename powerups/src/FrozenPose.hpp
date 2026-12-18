#pragma once
#include "gfx/Renderer.h"
#include "actors/fBase.h"
#include "IceCore.hpp"

// USA Gold only. Cache a model's original pose per freeze, never retaining
// an object for dereference on a later draw. Parts record identity only.
// Registry accesses are scoped to the exact owner's drawPack call.
namespace frostpose {
struct Part {
    const void* identity;
    float x, y, z;
};
struct Pose {
    Part parts[12];
    void clear() {for (auto& part : parts) part.identity=nullptr;}
    bool seen() const {return parts[0].identity!=nullptr;}
};
static Pose poses[ice::maxBlocks];
static int drawing=-1;

inline int find(const ice::Sim& sim,const fBase* actor) {
    if(actor && actor->isActorActive() && !actor->isDeleteRequested()) {
        const int id=actor->getId().getValue();
        for(int i=0;i<ice::maxBlocks;++i) {
            const auto& b=sim.blocks[i];
            if(b.active() && b.enemy.id==id) return i;
        }
    }
    return -1;
}

inline void relocate(const ice::Sim& sim,SkeletalModelWrapper* wrapper,float playerZ) {
    if(drawing<0 || !wrapper) return;
    const auto& b=sim.blocks[drawing];
    if(!b.active()) return;
    auto* model=wrapper->getModel();
    if(!model || model->GetParent()) return;
    auto& t=model->Transform();
    const auto pos=t.GetTranslate();
    auto& pose=poses[drawing];
    for(auto& part:pose.parts) {
        if(!part.identity) {
            part.identity=model;
            part.x=pos.x;
            part.y=pos.y;
            part.z=pos.z;
        }
        if(part.identity!=model) continue;
        float x=part.x+(b.body.x-b.enemy.body.x);
        float y=part.y+(b.body.y-b.enemy.body.y);
        // A Goomba normally renders on the enemy plane, well behind
        // the player. Put it just inside the glass while crossing the
        // cap. Only change the draw matrix, never the collision layer.
        const float z=b.phase==ice::Phase::Held ? playerZ+16.f : part.z;
        if(x!=pos.x || y!=pos.y || z!=pos.z) {
            t.SetTranslate(x,y,z);
            wrapper->updateTransform();
        }
        return;
    }
}
} // namespace frostpose
