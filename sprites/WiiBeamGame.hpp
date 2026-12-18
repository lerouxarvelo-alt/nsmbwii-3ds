#pragma once
#include "WiiBeam.hpp"
#include "WiiBeamData.hpp"
#include "WiiItem.hpp"
#include "collider/LineCollision.h"

#ifndef TWIN_BEAM_MOTION
#define TWIN_BEAM_MOTION 1
#endif
#ifndef TWIN_BEAM_RIGHT_HIGH
#define TWIN_BEAM_RIGHT_HIGH campaign::Up
#endif
#ifndef TWIN_BEAM_LEFT_HIGH
#define TWIN_BEAM_LEFT_HIGH campaign::Down
#endif
#ifndef TWIN_BEAM_AXIS_SIGN
#define TWIN_BEAM_AXIS_SIGN 1
#endif

namespace wii_beam {
using campaign_item::RigidModel;
constexpr unsigned slots=sizeof(meshes)/sizeof(*meshes);

static Sample sensor() {
#if TWIN_BEAM_MOTION
    // USA Gold ControllerMgr::calc already invokes the pad device's sensor
    // reader. Never initialize HID a second time or enable a sensor globally.
    auto* manager=campaign::mem<u8*>(0x005f3b38);
    if(!manager || !campaign::at<unsigned>(manager,0xc8) ||
       campaign::at<unsigned>(manager,0xcc)!=4)return {};
    auto* node=campaign::at<u8*>(manager,0xc0);
    if(!node || node==manager+0xc0)return {};
    auto* device=node-4;
    if(campaign::at<unsigned>(device,0)!=0x005d133c ||
       campaign::at<u8*>(device,16)!=manager ||
       !campaign::at<unsigned>(device,0x15dc) ||
       !(campaign::at<unsigned>(device,0x1634)&4))return {};
    return {TWIN_BEAM_AXIS_SIGN*campaign::at<s16>(device,0x15e0),
            campaign::at<s16>(device,0x15e2),campaign::at<s16>(device,0x15e4)};
#else
    return {};
#endif
}

static void fetch(ResourceMgr* mgr) {
    unsigned key=campaign::levelKey();
    if(key==0x0102 || key==0x0204)
        for(auto& m:meshes)RigidModel::load(mgr,m.name,m.path);
}
static void unload(ResourceMgr* mgr) {
    for(auto& m:meshes)RigidModel::release(mgr,m.name);
}

static unsigned texel(float x,float y) {
    int u=int(16.f+16.f*x),v=int(16.f-16.f*y);
    return unsigned((v<0?0:v>31?31:v)*32+(u<0?0:u>31?31:u));
}

// The course renderer creates 64-sample response ramps with [-31,31]
// dot projection. The diffuse channel is ramp 2. Ramp 6 is a 16th power.
static float dot(const Ray& light,float x,float y,float z) {
    return x*light.x+y*light.y+z*light.z;
}
static float ramp(float d) {
    float gain=(15.5f+31.f*d)/47.f;
    return gain<0.f?0.f:gain>1.f?1.f:gain;
}
static float rim(float d) {
    float gain=(.5f+31.f*d)/31.f;
    if(gain<=0.f)return 0.f;
    if(gain>=1.f)return 1.f;
    gain*=gain;gain*=gain;gain*=gain;
    return gain*gain;
}
static u8 saturated(float value) {return value>=255.f?255:u8(value+.5f);}

// The USA symbol map exports the non-deleting D2 destructor for these lines.
extern "C" void destroyLine(LineCollision*) asm("_ZN13LineCollisionD2Ev");

struct Beam {
    alignas(ActorBase) u8 base[sizeof(ActorBase)];
    alignas(LineCollision) u8 shape[sizeof(LineCollision)];
    alignas(Vec2f) u8 points[sizeof(Vec2f)*2];
    alignas(BasicRideLine) u8 segments[sizeof(BasicRideLine)*2];
    ActorBase* owner;
    LineCollision* line;
    const Site* site;
    RigidModel model;
    Controller control;
    int drawnRoll;
    unsigned drawnColor,drawnFrame;
    bool prepared;

    void clear() {
        if(line) {
            auto* mgr=ActorBgCollisionMgr::instance();
            if(mgr && mgr->activeListContains(*line))mgr->removeFromList(*line);
            destroyLine(line);
            owner->ActorBase::~ActorBase();
            owner=nullptr;
            line=nullptr;
        }
        model.clear();
        site=nullptr;
        control={};
        prepared=false;
    }

    void setup(const Site& spec) {
        auto* mgr=ActorBgCollisionMgr::instance();
        if(!mgr)return;
        auto& packet=*reinterpret_cast<ActorBase::CreateInfo* volatile*>(0x005e2cb8);
        auto* saved=packet;
        packet=nullptr;
        owner=::new(base) ActorBase();
        packet=saved;
        owner->position=owner->lastPosition=Vec3f(float(spec.x),-float(spec.y),-128.f);
        owner->layer=0;
        // Maintain both line samples so Gold can transport a rider through
        // the turn. The +8 contact offset rotates with the plank.
        auto* segment=::new(segments) BasicRideLine();
        auto* previous=::new(segments+sizeof(BasicRideLine)) BasicRideLine();
        auto* xy=::new(points) Vec2f(0,0);
        ::new(points+sizeof(Vec2f)) Vec2f(0,0);
        line=::new(shape) LineCollision(1,xy,segment,previous);
        Vec2f edges[]={{-halfSpan,top},{halfSpan,top}};
        const LineCollision::Info info={Vec2f(0,0),Vec2f(0,0),edges,Angle(0)};
        line->setup(owner,info);
        // At the tip one tick can span 6.25 units. Sweep across the whole
        // move so a stationary rider stays attached during a rapid tilt.
        campaign::at<float>(line,0x150)=8.f; // LineCollision::mThickness
        line->setSurfaceType(10);
        mgr->addToList(*line);
        site=&spec;
    }

    void tick(PlayerObject* p) {
        bool on=p && !p->isInDemo && p->isNowBgCross(BgCross::cFoot) &&
                p->bgCollisionCheck.getCollisionOwnerFoot()==line;
        auto* pad=on?campaign::controller():nullptr;
        const unsigned held=pad?campaign::at<unsigned>(pad,0x110):0;
        const Sample gravity=on?sensor():Sample{};
        unsigned cues=control.tick(on?(p->isLuigi?2:1):0,
                                   held&TWIN_BEAM_RIGHT_HIGH,held&TWIN_BEAM_LEFT_HIGH,gravity);
        line->setAngle(Angle(int(unsigned(-control.motor.roll)<<16)));
        line->execute();
#if TWIN_AMBIENT
        if(cues&boarded)playSfx(wii_ambient::RemoteControlOn,owner->position,false);
        if(cues&released)playSfx(wii_ambient::RemoteControlOff,owner->position,false);
        if(cues&clicked)playSfx(wii_ambient::BeamClick,owner->position,false);
#endif
#if TWIN_BEAM_TRACE
        if(cues)campaign::trace("beam",site->x,control.motor.roll,
                                 int(p->position.y*10),cues|(gravity.valid()?16:0));
#endif
        (void)cues;
    }

    bool visible(const BgScrollMgr* camera) const {
        if(!site || !camera)return false;
        float x=owner->position.x-camera->screenCenterX;
        float y=owner->position.y-camera->screenCenterY;
        float h=camera->screenHeight*.5f+90.f,w=camera->screenWidth*.5f+128.f;
        return x>-w && x<w && y>-h && y<h;
    }

    void updateMesh() {
        drawnRoll=control.motor.roll;
        drawnColor=control.palette;
        drawnFrame=control.frame;
        const auto& pose=badge[drawnFrame];
        const auto& lamp=lamps[site->scene];
        auto* bytes=model.src;
        auto* v=reinterpret_cast<float*>(bytes+0x9e4+
                    reinterpret_cast<const u32*>(bytes)[0x9e4/4]);
        unsigned i=0;
        for(unsigned bone=0;bone<3;++bone) {
            const auto spin=Rotation::joint(drawnRoll,bone);
            const float scale=bone==1?pose.scale:1.f;
            const float z=3.f+(bone==1?5.f:bone==2?-pose.gear:0.f);
            for(;i<ends[bone];++i,v+=9) {
                const auto& a=vertex[i];
                v[0]=(spin.c*a.x-spin.s*a.y)*scale;
                v[1]=(spin.s*a.x+spin.c*a.y)*scale;
                v[2]=a.z*scale+z;
                v[7]=a.v+.25f*drawnColor;
                // GX projects the rotating hard normals into two independent
                // intensity maps. Its environment SRT carries a -20 deg turn.
                const float x=spin.c*v[3]-spin.s*v[4],y=spin.s*v[3]+spin.c*v[4];
                const float nz=v[5];
                const float light=ramp(dot(lamp.fill,x,y,nz));
                const float shine=ramp(dot(lamp.shine,x,y,nz))*lamp.shine.rgb[0];
                const float edge=rim(dot(lamp.rim,x,y,nz))*lamp.rim.rgb[0];
                const unsigned reflection=environment[texel(.93969262f*x+.34202014f*y,
                                                              .93969262f*y-.34202014f*x)];
                auto* col=reinterpret_cast<u8*>(v+8);
                for(unsigned k=0;k<3;++k)
                    col[k]=saturated(lamp.ambient[k]+light*lamp.fill.rgb[k]);
                col[3]=saturated((reflection+shine+edge)*(a.alpha[drawnColor]/255.f));
            }
        }
        prepared=true;
    }

    void draw(bool& synchronized) {
        const auto& resource=meshes[site->slot];
        if(!model.prepare(resource.name,meshBytes,pointCount))return;
        if(!prepared || drawnRoll!=control.motor.roll || drawnColor!=control.palette ||
           drawnFrame!=control.frame) {
            if(!synchronized) {
                dynamicgfx::finishDraws();
                synchronized=true;
            }
            updateMesh();
        }
        Mtx34 matrix;
        matrix.rows[0][0]=1;matrix.rows[0][1]=0;
        matrix.rows[0][2]=0;matrix.rows[0][3]=owner->position.x;
        matrix.rows[1][0]=0;matrix.rows[1][1]=1;
        matrix.rows[1][2]=0;matrix.rows[1][3]=owner->position.y;
        matrix.rows[2][0]=0;matrix.rows[2][1]=0;
        matrix.rows[2][2]=1;matrix.rows[2][3]=owner->position.z;
        model.submit(matrix);
    }
};

static Beam beams[slots];

static bool here(const Site& site,unsigned key,const StageInfo* room) {
    return room && key==site.key && room->area==site.area && room->zone==site.zone;
}

static void clear() {
    for(auto& b:beams)b.clear();
}

static void tick(PlayerObject* p) {
    const auto key=campaign::levelKey();
    auto* room=StageInfo::instance();
    for(auto& b:beams)if(b.site && !here(*b.site,key,room))b.clear();
    if(key!=0x0102 && key!=0x0204)return;
    for(auto& site:sites)if(here(site,key,room)) {
        auto& b=beams[site.slot];
        if(!b.site)b.setup(site);
        if(b.site)b.tick(p);
    }
}
static void draw() {
    if(!Renderer::instance())return;
    bool synchronized=false;
    auto* camera=BgScrollMgr::instance();
    for(auto& b:beams)
        if(b.visible(camera) && here(*b.site,campaign::levelKey(),StageInfo::instance()))
            b.draw(synchronized);
}
} // namespace wii_beam
