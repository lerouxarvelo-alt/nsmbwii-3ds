#pragma once
#include "WiiItem.hpp"
#include "WiiPokey.hpp"
#include "WiiPokeyData.hpp"

namespace wii_pokey {
using campaign_item::ItemModel;
// Sanbo's element array is allocated by 003bdce0. The native drawing
// pass reads the enabled byte, model and transform for each element.
// Keep Gold in charge of AI, ledges, quicksand, damage, gravity and ice.
struct Element {
    u32 table;
    void* model;
    u8 beforePose[0x38-8];
    Vec3f position;
    u32 pitch,yaw,roll;
    Vec3f scale;
    float spare[2];
    int rank;
    u32 state;
    u8 active;
    u8 pad[3];
    ActorCollisionCheck collision;
};
struct Parts {
    unsigned total;
    Element** items;
    u32 target;
    Vec3f initial;
    unsigned alive,capacity;
};
static_assert(__builtin_offsetof(Element,collision)==0x70 &&
              __builtin_offsetof(Element,active)==0x6c && sizeof(Parts)==0x20,
              "supported Sanbo layout");
static Parts& view(ActorBase* a) {
    return *reinterpret_cast<Parts*>(reinterpret_cast<u8*>(a)+0x1060);
}
static bool relevant(const ActorBase* a) {
    return a && a->profileId==ProfileId::Sanbo &&
           marked(a->spriteData2,campaign::levelKey());
}
static Beat beat;
static Meal meal;
static ActorBase* drawing;
static ItemModel heads[2][8],bodies[2][20];
static unsigned used[4];
static void nextList() {for(auto& count:used)count=0;}
static void fetch(ResourceMgr* mgr) {
    if(campaign::levelKey()!=room)return;
    for(auto& spec:meshes)ItemModel::load(mgr,spec.name,spec.path);
}
static void clear() {
    for(auto& row:heads)for(auto& model:row)model.clear();
    for(auto& row:bodies)for(auto& model:row)model.clear();
    drawing=nullptr;meal={};beat={};nextList();
}
static void unload(ResourceMgr* mgr) {
    for(auto& spec:meshes)ItemModel::release(mgr,spec.name);
}
static void tick() {
    if(campaign::levelKey()!=room)return;
    // Same BGM cue test as Gold's ItemBase::handleDance at 41c4e0.
    auto* state=*reinterpret_cast<void**>(0x005e75f0);
    bool cue=state && reinterpret_cast<bool(*)(void*)>(0x004adb44)(state);
    if(beat.advance(cue)) {
#ifdef TWIN_DEBUG
        campaign::trace("sanbo-beat",frame,beat.left,beat.fruit,0);
#endif
    }
}
static ActorBase* scope(fBase* a) {
    auto* prior=drawing;
    drawing=a && a->profileId==ProfileId::Sanbo && relevant(static_cast<ActorBase*>(a))
                ?static_cast<ActorBase*>(a):nullptr;
    return prior;
}
// Sine of an unsigned Gold full-turn angle, independent of libm.
static float sine(unsigned a) {
    float x=float(a&0x3fffffffu)*(1.f/1073741824.f);
    if(a&0x40000000u)x=1-x;
    x*=1.5707963268f;
    float x2=x*x;
    float out=x*(1+x2*(-.166666667f+x2*(.008333333f+x2*(-.0001984127f+x2*.0000027557f))));
    return a&0x80000000u?-out:out;
}
static bool submit(const Vec3f& at,unsigned pitch,unsigned yaw,unsigned roll,
                   bool head,bool fruit,float factor) {
    unsigned kind=unsigned(!head)+2*unsigned(fruit);
    auto& spec=meshes[kind];
    auto& cursor=used[kind];
    if(cursor>=(head?8u:20u) || !Renderer::instance())return false;
    auto& item=head?heads[fruit][cursor]:bodies[fruit][cursor];
    if(!item.prepare(spec.name,spec.bytes,spec.vertices))return false;
    ++cursor;
    float cx=sine(pitch+0x40000000u),sx=sine(pitch);
    float cy=sine(yaw+0x40000000u),sy=sine(yaw);
    float cz=sine(roll+0x40000000u),sz=sine(roll);
    Mtx34 m;
    m.rows[0][0]=cy*cz+sy*sx*sz;m.rows[0][1]=sy*sx*cz-cy*sz;m.rows[0][2]=sy*cx;
    m.rows[1][0]=cx*sz;m.rows[1][1]=cx*cz;m.rows[1][2]=-sx;
    m.rows[2][0]=cy*sx*sz-sy*cz;m.rows[2][1]=cy*sx*cz+sy*sz;m.rows[2][2]=cy*cx;
    m.rows[0][3]=at.x;m.rows[1][3]=at.y;m.rows[2][3]=at.z;
    item.submit(m,factor);
    return true;
}
static bool draw(void* native) {
    if(!drawing || !native || frostpose::drawing>=0)return false;
    auto& a=view(drawing);
    if(!a.items || a.total>9)return false;
    for(unsigned i=0;i<a.total;++i) {
        auto* el=a.items[i];
        if(!el || el->model!=native || !el->active)continue;
        unsigned tilt=beat.fruit && i?unsigned(-3640)*65536u:0;
        return submit(el->position,el->pitch,el->yaw,el->roll+tilt,i==0,beat.fruit,beat.scale());
    }
    return false;
}
#if TWIN_MOUNT
static void detach(Element* el) {
    if(!el || !el->active)return;
    // Sanbo::removeCollisionCheck uses the exact same membership test
    // and operation at 3bf3d0. The actor retains its own element storage.
    if(reinterpret_cast<bool(*)(void*)>(0x003f71a8)(el))
        reinterpret_cast<void(*)(void*)>(0x003f7098)(el);
    el->active=false;
}
static bool take(const ice::Box& sensor,ice::Target& out) {
    auto* mgr=ActorCollisionCheckMgr::instance();
    if(meal.pieces || !mgr || campaign::levelKey()!=room)return false;
    for(auto* n=mgr->activeList.front();n;n=n->next) {
        auto* hit=n->obj;
        if(!hitbox(hit))continue;
        auto* a=hit->owner;
        if(!relevant(a) || !ready(a) || !a->doExecute || a->layer!=game.layer)continue;
        ice::Box part;
        if(!shape(hit,part) || !sensor.touches(part))continue;
        auto& list=view(a);
        if(!list.items || list.total>9)continue;
        for(unsigned i=0;i<list.total;++i) {
            auto* el=list.items[i];
            if(!el || &el->collision!=hit || !el->active)continue;
            const bool entire=beat.fruit || !i;
            unsigned taken=0,remain=0;
            for(unsigned k=0;k<list.total;++k) {
                auto* current=list.items[k];
                if(!current || !current->active)continue;
                if(!entire && i!=k){++remain;continue;}
                if(!beat.fruit && !i && k)
                    spawnEffect(BR_Mr_LandSmokeStar_2,current->position);
                detach(current);
                ++taken;
            }
            if(!remain)a->requestDelete();
            else {
                // Gold re-numbers the surviving parts at 3be128 on its
                // next execute. Reapply the Wii table after shortening.
                const float dx=speed(remain);
                a->speed.x=a->speed.x<0?-dx:dx;
            }
            meal={beat.fruit?taken:1,beat.fruit,i==0};
            out={Meal::token,ice::Kind::Rooted,part};
#ifdef TWIN_DEBUG
            campaign::trace("sanbo-take",unsigned(a->position.x),i,taken,remain);
#endif
            return true;
        }
    }
    return false;
}
static void carry(const ice::Target& piece,float dx,float dy,float z) {
    if(!meal.alive(piece.id))return;
    Vec3f pos(piece.body.x+dx,piece.body.y+.5f*piece.body.h+dy,z+12);
    submit(pos,0,0,0,meal.head,meal.fruit,.85f);
}
static bool bounce(PlayerObject* p,ActorBase* a) {
    if(!relevant(a) || !ready(a) || p->speed.y>0 || !a->doExecute)return false;
    auto& list=view(a);
    if(!list.items || !list.total || list.total>9 || !list.items[0])return false;
    auto* head=list.items[0];
    if(!head->active || ice::absval(p->position.x-head->position.x)>16 ||
       p->position.y<head->position.y-2 || p->position.y>head->position.y+15)return false;
    const float dy=p->key.buttonsHeld&PlayerKey::BUTTON_JUMP?5.1f:3.4f;
    p->position.y=head->position.y+9;
    p->setJump(dy,p->speedX,true,1,1,false);
    p->speed.y=dy;
    playSfx(SE_PLY_LAND_YOSHI,p->position,false);
#ifdef TWIN_DEBUG
    campaign::trace("sanbo-bounce",unsigned(a->position.x),unsigned(-p->position.y),0,0);
#endif
    return true;
}
#endif
} // namespace wii_pokey

mw_bl(0x003befbc)
bool wiiPokeyAllocate(ActorBase* a) {
    if(wii_pokey::relevant(a)) {
        auto& parts=wii_pokey::view(a);
        parts.alive=parts.capacity=wii_pokey::size(a->spriteData2);
#ifdef TWIN_DEBUG
        campaign::trace("sanbo",unsigned(a->position.x),parts.capacity,a->spriteData2,0);
#endif
    }
    return reinterpret_cast<bool(*)(ActorBase*)>(0x003bdce0)(a);
}

mw_bl(0x003bef10)
void wiiPokeyModel(void* native,unsigned flags) {
    if(!wii_pokey::draw(native))
        reinterpret_cast<void(*)(void*,unsigned)>(0x002a6e34)(native,flags);
}
