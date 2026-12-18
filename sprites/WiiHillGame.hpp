#pragma once
#include "WiiCoin.hpp"
#include "WiiCoinData.hpp"
#include "WiiWheel.hpp"
#include "WiiItem.hpp"

namespace wii_hills {
struct Mesh {
    const char *name,*path;
    unsigned bytes,count;
};
}
#include "WiiHillData.hpp"

namespace wii_hills {
using campaign_item::RigidModel;
using wii_coins::Hill;
using wii_coins::Room;
static_assert(sizeof(wii_coins::hills)/sizeof(Hill)==94,"Missing Wii hill placements");
static_assert(sizeof(meshes)/sizeof(Mesh)==11,"Missing Wii hill resources");
static unsigned meshIndex(unsigned type) {return type<5 ? type : 5+2*(type-5);}
static void fetch(ResourceMgr* mgr) {
    const unsigned key=campaign::levelKey();
    for(const auto& room:wii_coins::rooms) {
        if(room.key!=key)continue;
        for(unsigned i=0;i<room.nHills;++i) {
            const unsigned type=wii_coins::hills[room.hill+i].type();
            const unsigned ix=meshIndex(type);
            RigidModel::load(mgr,meshes[ix].name,meshes[ix].path);
            if(type>=5)RigidModel::load(mgr,meshes[ix+1].name,meshes[ix+1].path);
        }
    }
}
static void unload(ResourceMgr* mgr) {
    for(const auto& mesh:meshes)RigidModel::release(mgr,mesh.name);
}

// All hills in one room share the same simulation clock. Physics can be
// streamed independently, without restarting the angle of a distant hill.
struct Active {
    const Hill* hill;
    wii_wheel::Wheel wheel;
    unsigned turn;
    void leave() {
        hill=nullptr;
        wheel.detach();
    }
};
static Active bodies[14];
static RigidModel models[11][12];
static const Room* room;
static unsigned age;
static const Room* viewRoom(unsigned key,const StageInfo* info) {
    if(!info || (key!=0x0101 && key!=0x0106 && key!=0x0602 && key!=0x0802 && key!=0x0803))return nullptr;
    if(room && room->key==key && room->area==info->area && room->zone==info->zone)return room;
    for(const auto& r:wii_coins::rooms)
        if(key==r.key && r.area==info->area && r.zone==info->zone && r.nHills)return &r;
    return nullptr;
}
static bool rendered;
static void clear() {
    if(!room && !rendered)return;
    rendered=false;
    for(auto& active:bodies)active.leave();
    for(auto& row:models)for(auto& item:row)item.clear();
    room=nullptr;
    age=0;
}
static void tick(PlayerObject* p) {
    const auto key=campaign::levelKey();
    auto* info=StageInfo::instance();
    auto* cam=BgScrollMgr::instance();
    const auto* here=cam?viewRoom(key,info):nullptr;
    if(here!=room) {
        if(room)clear();
        room=here;
    }
    if(!room)return;
    ++age;
    auto near=[&](const Hill& h) {
        const float dx=h.x-cam->screenCenterX, dy=h.centerY()-cam->screenCenterY;
        const float w=h.radius()+.5f*cam->screenWidth+96;
        const float v=h.radius()+.5f*cam->screenHeight+96;
        return dx>=-w && dx<=w && dy>=-v && dy<=v;
    };
    for(auto& a:bodies)if(a.hill && !near(*a.hill))a.leave();
    for(unsigned i=0;i<room->nHills;++i) {
        const auto& h=wii_coins::hills[room->hill+i];
        if(!near(h))continue;
        Active* slot=nullptr;
        for(auto& a:bodies) {
            if(a.hill==&h) {slot=&a;break;}
            if(!a.hill && !slot)slot=&a;
        }
        if(!slot)continue;
        const float z=-20.f-10.f*((h.settings>>16)&15);
        const unsigned turn=h.angle(age);
        if(!slot->hill) {
            if(!slot->wheel.attach(Vec3f(h.x,h.centerY(),z),h.radius(),h.layer,turn))continue;
            slot->hill=&h;
#if TWIN_COIN_TRACE
            campaign::trace("hill attach",h.x,h.y,h.speed(),int(z));
#endif
        }
        slot->turn=turn;
        slot->wheel.tick(turn);
#if TWIN_COIN_TRACE
        if(!(age&15) && p->position.x>=h.x-h.radius() && p->position.x<=h.x+h.radius())
            campaign::trace("hill pos",h.x,int(p->position.x),int(-p->position.y*10),int(p->posDelta.x*100));
#endif
    }
}
static void draw() {
    // Visible through the opening iris and while an exit pipe owns control.
    // Room time starts at the first simulation tick. No collision is ever
    // attached from the draw callback.
    const auto* here=viewRoom(campaign::levelKey(),StageInfo::instance());
    auto* camera=BgScrollMgr::instance();
    if(!here || !Renderer::instance() || !camera)return;
    rendered=true;
    unsigned used[11]={};
    for(unsigned i=0;i<here->nHills;++i) {
        const auto& h=wii_coins::hills[here->hill+i];
        const float dx=h.x-camera->screenCenterX,dy=h.centerY()-camera->screenCenterY;
        const float w=h.radius()+camera->screenWidth*.5f+18;
        const float v=h.radius()+camera->screenHeight*.5f+18;
        if(dx<-w || dx>w || dy<-v || dy>v)continue;
        const unsigned type=h.type();
        const unsigned turn=h.angle(here==room?age:0);
        const float s=wii_coins::sine(turn),c=wii_coins::sine(turn+0x4000);
        const float scale=type ? 1.f : h.radius()*(1.f/160);
        for(unsigned part=0;part<(type>=5?2u:1u);++part) {
            const unsigned index=meshIndex(type)+part;
            if(used[index]>=12)continue;
            auto& item=models[index][used[index]++];
            const auto& m=meshes[index];
            if(!item.prepare(m.name,m.bytes,m.count))continue;
            const float depth=-20.f-10.f*((h.settings>>16)&15)-float(part);
            Mtx34 mat;
            mat.rows[0][0]=c; mat.rows[0][1]=-s;mat.rows[0][2]=0;mat.rows[0][3]=h.x;
            mat.rows[1][0]=s; mat.rows[1][1]= c;mat.rows[1][2]=0;mat.rows[1][3]=h.centerY();
            mat.rows[2][0]=0;mat.rows[2][1]=0;mat.rows[2][2]=1;mat.rows[2][3]=depth;
            item.submit(mat,scale);
        }
    }
}
} // namespace wii_hills
