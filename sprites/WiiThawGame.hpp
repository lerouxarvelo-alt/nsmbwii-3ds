#pragma once
#include "course/TileLayer.h"
#include "WiiThaw.hpp"

namespace wii_thaw {
static Field field;
static void clear() {field.clear();}

struct Room {
    TileLayer* layer;
    BgScrollMgr* camera;

    u16* cell(Cell c) const {
        if(c.x>=16384 || c.depth>=8192)return nullptr;
        u32 page=0;
        auto* tile=layer->getTilePtr(c.x,c.depth,&page);
        return page?tile:nullptr;
    }
    bool near(Cell c) const {
        return !camera || (ice::absval(c.x-camera->screenCenterX)<196 &&
                           ice::absval(c.depth+camera->screenCenterY)<144);
    }
    void steam(Cell c,unsigned original) const {
        (void)original;
        const Vec3f center(c.x+8.f,-float(c.depth)-8.f,400.f);
        playSfx(SE_P_FireBall_SPLASH,center,false);
        spawnEffect(BR_Cm_FireballWaterHit,center);
#ifdef TWIN_DEBUG
        campaign::trace("thaw",field.frame,original,c.x,c.depth);
#endif
    }
};

static void tick(PlayerObject* player) {
    if(campaign::levelKey()!=0x0907 || !TileLayer::Layer1)return;
    Room room{TileLayer::Layer1,BgScrollMgr::instance()};
    field.animate(room);
    auto* mgr=ActorCollisionCheckMgr::instance();
    if(!mgr)return;
    // Ice balls intentionally leave both states unchanged. Native fire
    // from players, Fire Bros and Fire Piranhas can open either ice block.
    for(auto* node=mgr->activeList.front();node;node=node->next) {
        auto* collision=node->obj;
        auto* actor=collision?collision->owner:nullptr;
        if(!actor || actor->layer!=player->layer || !actor->doExecute ||
           !actor->visible || actor->isDeleteRequested() || actor->deleteLater)continue;
        switch(actor->profileId) {
            case ProfileId::FireBallPlayer:
            case ProfileId::FireBallBros:
            case ProfileId::FireBallPakkun:break;
            default:continue;
        }
        const auto& box=collision->info;
        if(box.halfSize.x<=0 || box.halfSize.x>14 ||
           box.halfSize.y<=0 || box.halfSize.y>14)continue;
        const auto& p=actor->position;
        Fire ball{p.x+box.centerOffset.x,-p.y-box.centerOffset.y,
                  box.halfSize.x+1.f,box.halfSize.y+1.f,actor->speed.x,-actor->speed.y};
        if(!field.strike(room,ball))continue;
        // requestDelete is deferred by the native actor manager.
        actor->requestDelete();
    }
}
}
