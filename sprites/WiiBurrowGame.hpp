#pragma once
#include "WiiBurrow.hpp"
#include "WiiBurrowData.hpp"
#include "WiiItem.hpp"
#include "collider/LoopRideLineBgCollision.h"
#include "course/Course.h"

namespace wii_burrow {
using campaign_item::RigidModel;
constexpr unsigned total=sizeof(sites)/sizeof(*sites);
constexpr unsigned parts=sizeof(assets)/sizeof(*assets);
static_assert(total==3 && parts==9,"Wii USA Rev 2 rolling pipe assets");
static RigidModel objects[parts];

static unsigned piece(const Site& h,unsigned i) {
    // Soil and lip, pipe and, on the underground mesh, the extra end face.
    return i==3?6:i==2?7+(h.model==1):h.model*2+i;
}
static void fetch(ResourceMgr* mgr) {
    const auto key=campaign::levelKey();
    for(const Site& h:sites)if(h.key==key) {
        for(unsigned i=0;i<(h.model==2?4u:3u);++i) {
            const Art& mesh=assets[piece(h,i)];
            RigidModel::load(mgr,mesh.key,mesh.path);
        }
    }
}
static void unload(ResourceMgr* mgr) {
    for(const Art& mesh:assets)RigidModel::release(mgr,mesh.key);
}

// Preserve both sets of line segments and the surface contact list. No
// per-tick allocation and no registration of an artificial sprite.
struct Rim {
    Vec2f points[Site::maxSides+1];
    BasicRideLine current[Site::maxSides],previous[Site::maxSides];
};
struct Body {
    alignas(ActorBase) u8 actorBytes[sizeof(ActorBase)];
    alignas(LoopRideLineBgCollision) u8 shapeBytes[sizeof(LoopRideLineBgCollision)];
    alignas(Rim) u8 rimBytes[sizeof(Rim)];
    ActorBase* owner;
    LoopRideLineBgCollision* solid;
    const Site* site;
    unsigned turn,age;
    bool entering;

    void clear() {
        if(solid) {
            auto* mgr=ActorBgCollisionMgr::instance();
            if(mgr && mgr->activeListContains(*solid))mgr->removeFromList(*solid);
            // Gold's loop holds views into rimBytes, not owning buffers.
            // Its retail vtable has no derived deleting destructor.
            solid->BgCollision::~BgCollision();
            reinterpret_cast<Rim*>(rimBytes)->~Rim();
            owner->ActorBase::~ActorBase();
        }
        solid=nullptr;
        owner=nullptr;
        site=nullptr;
        entering=false;
    }
    void attach(const Site& h,unsigned angle) {
        auto* mgr=ActorBgCollisionMgr::instance();
        if(!mgr)return;
        auto& packet=*reinterpret_cast<ActorBase::CreateInfo* volatile*>(0x005e2cb8);
        auto* prior=packet;
        packet=nullptr;
        owner=::new(actorBytes) ActorBase();
        packet=prior;
        owner->position=owner->lastPosition=Vec3f(h.x,-float(h.depth),-20.f);
        owner->layer=h.layer;
        auto* rim=::new(rimBytes) Rim();
        Vec2f initial[Site::maxSides];
        unsigned n=h.outline([&](unsigned k,Vec v){initial[k]=Vec2f(v.x,v.y);});
        solid=::new(shapeBytes) LoopRideLineBgCollision(n,rim->points,rim->current,rim->previous);
        // The second vector is the rotation pivot in Gold. Bounds are
        // computed from the transformed lines, not supplied here.
        LoopRideLineBgCollision::Info info{Vec2f(0,0),Vec2f(0,0),initial,int(angle<<16)};
        solid->setup(owner,info);
        solid->setType(BgCollision::TYPE_SOLID);
        mgr->addToList(*solid);
        turn=angle;
        age=0;
        site=&h;
#ifdef TWIN_DEBUG
        campaign::trace("pipe hill",h.x,h.depth,h.entry(),turn);
#endif
    }
    bool enter(PlayerObject* p,unsigned opening) {
        // The source exit ID targets the normal native area transition.
        // Retain Gold's fade, audio, suit pose, flag and return entrance.
        auto* info=StageInfo::instance();
        auto* data=CourseData::instance();
        if(!info || !data)return false;
        auto* course=data->getFile(info->area);
        if(!course || !course->getEntranceById(site->entry()))return false;
        if(!reinterpret_cast<bool(*)(PlayerObject*)>(0x00499e3c)(p))return false;
        const auto mouth=site->mouth(turn,opening);
        const Vec3f oldTarget=p->demoTargetPosition,oldStart=p->_155C;
        p->_155C=Vec3f(mouth.x,mouth.y,p->position.z);
        p->demoTargetPosition=p->_155C;
        p->demoTargetPosition.y-=p->powerup==Powerup::cMini?16.f:32.f;
        using Enter=bool(*)(PlayerObject*,unsigned,unsigned);
        if(!reinterpret_cast<Enter>(0x001fa05c)(p,site->entry(),1)) {
            p->demoTargetPosition=oldTarget;
            p->_155C=oldStart;
            return false;
        }
        p->offStatus(PlayerStatus::cDisplayOutDead);
        if(p->_1568!=2)reinterpret_cast<void(*)(PlayerObject*)>(0x001fc80c)(p);
        p->onStatus(PlayerStatus::c200);
#ifdef TWIN_DEBUG
        campaign::trace("pipe enter",site->entry(),int(mouth.x),int(-mouth.y),turn);
#endif
        return true;
    }
    void step(PlayerObject* p,unsigned time,bool mounted) {
        if(!solid || entering)return;
        turn=site->angle(time);
        solid->setAngle(Angle(int(turn<<16)));
        solid->execute();
        if(p->layer!=site->layer || !p->isNowBgCross(BgCross::cFoot))return;
        const auto at=p->position;
        const int hole=site->lip(turn,at.x,at.y);
#ifdef TWIN_DEBUG
        if((time&31)==0 && at.x+420>site->x && at.x<site->x+420)
            campaign::trace("wheel step",int(at.x),int(-at.y),turn,hole+1);
#endif
        if(hole<0 || !(p->key.buttonsHeld&PlayerKey::BUTTON_DOWN) ||
           p->powerup==Powerup::cMega || p->isInDemo || p->isStatus(PlayerStatus::cInsideDokan) ||
           p->isStatus(PlayerStatus::cStopExecute) || p->isStatus(PlayerStatus::cGoalPoleTouched))return;
        if(mounted)return;
        if(!p->isEnableDokanInStatus() || p->bgCollisionCheck.getCollisionOwnerFoot()!=solid)return;
        entering=enter(p,unsigned(hole));
    }
};
static Body live[2];
static bool active;
static void clear() {
    for(auto& b:live)b.clear();
    for(auto& m:objects)m.clear();
    active=false;
}
static void tick(PlayerObject* p,bool mounted=false) {
    const unsigned key=campaign::levelKey();
    auto* info=StageInfo::instance();
    if(!info || (key!=0x101 && key!=0x602) || !p) {
        if(active)clear();
        return;
    }
    auto* view=BgScrollMgr::instance();
    for(auto& b:live)if(b.site && (b.site->key!=key || b.site->area!=info->area || b.site->zone!=info->zone))
        b.clear();
    if(!view || view->screenWidth<=0 || view->screenHeight<=0)return;
    const bool running=!p->isInDemo && !p->isStatus(PlayerStatus::cStopExecute);
    for(const Site& h:sites) {
        if(key!=h.key || info->area!=h.area || info->zone!=h.zone)continue;
        active=true;
        Body& b=live[h.model==1];
        // Wii profiles 610/611 use the same 448 x 640 half-extents.
        // Their spawn origin is the crest, not the off-screen pivot.
        const int crest=int(h.depth)-400;
        if(!b.site) {
            // Match the moving camera's 16-unit cell test. A pipe starts
            // at its authored angle when its own left edge first enters
            // the scan. Time spent in a different room does not count.
            const int left=int(view->screenLeft),top=-int(view->screenTop);
            if(((left+int(view->screenWidth)+48)>>4)<((int(h.x)-448)>>4) ||
               ((left-32)>>4)>((int(h.x)+448)>>4) ||
               ((top+int(view->screenHeight)+32)>>4)<((crest-640)>>4) ||
               ((top-16)>>4)>((crest+640)>>4))continue;
            b.attach(h,h.start());
            if(!b.site)continue;
        } else if(!b.entering && (view->screenRight<h.x-528 || view->screenLeft>h.x+528 ||
                                  -view->screenBottom<crest-896 || -view->screenTop>crest+896)) {
            // Wii has a wider retirement margin than the spawn scan.
            // Crossing back after retirement creates a fresh actor.
            b.clear();
            continue;
        }
        if(running && !b.entering)++b.age;
        b.step(p,b.age,mounted);
    }
}
static void draw() {
    // The iris opens before player control. Use the authored resting angle
    // until the collision owner exists and its live angle after that.
    const unsigned key=campaign::levelKey();
    auto* info=StageInfo::instance();
    auto* view=BgScrollMgr::instance();
    if((key!=0x101 && key!=0x602) || !Renderer::instance() || !info || !view)return;
    for(const Site& h:sites) {
        if(h.key!=key || h.area!=info->area || h.zone!=info->zone)continue;
        const auto& b=live[h.model==1];
        const float x=h.x-view->screenCenterX, span=410+view->screenWidth*.5f;
        if(x < -span || x > span)continue;
        const Rotation r(b.site==&h?b.turn:h.angle(0));
        for(unsigned i=0;i<(h.model==2?4u:3u);++i) {
            const unsigned part=piece(h,i);
            RigidModel& m=objects[part];
            const Art& spec=assets[part];
            if(!m.prepare(spec.key,spec.bytes,spec.vertices))continue;
            // The inset pipe sits behind the turf, through an actual opening.
            const float z=(i==2?-60.f:i==1?-19.f:-20.f)-10*((h.settings>>16)&15);
            Mtx34 matrix;
            matrix.rows[0][0]= r.c;matrix.rows[0][1]=-r.s;matrix.rows[0][2]=0;matrix.rows[0][3]=h.x;
            matrix.rows[1][0]= r.s;matrix.rows[1][1]= r.c;matrix.rows[1][2]=0;matrix.rows[1][3]=-float(h.depth);
            matrix.rows[2][0]=0;matrix.rows[2][1]=0;matrix.rows[2][2]=1;matrix.rows[2][3]=z;
            m.submit(matrix);
        }
    }
}
} // namespace wii_burrow
