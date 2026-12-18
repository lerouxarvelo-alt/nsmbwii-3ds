#pragma once
// Native collection and reserve drop. The course and HUD continue to own
// the stock item, touch gating, falling behavior, sounds and collisions.
#if TWIN_RESCUE
#include "RescueGame.hpp"
#if TWIN_PATROL_GOOMBA
#include "PatrolGoombaArt.hpp"
#endif
#endif
#if TWIN_EXCLUSIVES
#include "Bosses.hpp"
#endif
static reserve::Box pocket;
#if TWIN_MAP
#include "MapOutfit.hpp"
#endif
static bloom::Bloom reserveBud;
static prize::Item reservePrizes[2];
static ItemBase* drawingGift;

static bool stockEnabled() {
    return session && ScCourse::instance() && controls &&
           (!StageInfo::instance() || StageInfo::instance()->mode==0);
}
#if TWIN_POKEY
#include "WiiPokeyGame.hpp"
#endif
#if TWIN_BLOCKS
#if TWIN_MOUNT
#include "WiiRiderGame.hpp"
#endif
#if TWIN_RAIL_BLOCKS
#include "WiiRailBlocks.hpp"
#endif
#if TWIN_FRIENDS
#include "GuestGame.hpp"
#endif
#include "Rewards.hpp"
#if TWIN_ROULETTE
#include "WiiRoulette.hpp"
#endif
#endif
#if TWIN_RING_PRIZES
#include "RingPrizes.hpp"
#endif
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
