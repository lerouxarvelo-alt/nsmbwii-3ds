#pragma once
#include "WiiCaps.hpp"
#include "WiiCapData.hpp"

namespace wii_caps {
using campaign_item::RigidModel;
static constexpr unsigned slots=6;
static_assert(sizeof(caps)/sizeof(Cap)==17 && sizeof(meshes)/sizeof(Mesh)==3,
              "Rebuild 1-5 mushroom assets");

static void fetch(ResourceMgr* mgr) {
    if(campaign::levelKey()==0x105)
        for(auto& m:meshes)RigidModel::load(mgr,m.name,m.path);
}
static void unload(ResourceMgr* mgr) {
    for(auto& m:meshes)RigidModel::release(mgr,m.name);
}
struct Body {
    alignas(ActorBase) unsigned char mem[sizeof(ActorBase)];
    ActorBase* owner;
    const Cap* site;
    wii_bolts::Surface<3> cap;
    void detach(){
        if(!owner)return;
        cap.detach();
        owner->~ActorBase();
        owner=nullptr;
        site=nullptr;
    }
    void attach(const Cap& c,ActorBgCollisionMgr* mgr) {
        // The constructor normally reads a packet from the current actor.
        // Our fixed, stage-owned line has no associated spawn packet.
        auto& packet=*reinterpret_cast<ActorBase::CreateInfo* volatile*>(0x005e2cb8);
        auto* original=packet;
        packet=nullptr;
        owner=::new(mem) ActorBase();
        packet=original;
        owner->layer=0;
        owner->position=owner->lastPosition=Vec3f(c.x,-float(c.y),0);
        float a=c.half(),b=c.shoulder();
        Vec2f xy[]={{-a-b,-b},{-a,0},{a,0},{a+b,-b}};
        cap.attach(owner,xy,mgr);
        site=&c;
    }
};
static constexpr wchar_t sheet[]=L"rom:/Demo/Sheets/SkyGarden.bin";
static AtlasCanvas<16,24,sheet,32> canvas;
static struct {
    Body bodies[slots];
    RigidModel model[3];
    wii_flora::Motion wind;
    unsigned last,colors;
    bool active;
    float center;
} scene;

static void clear(){
    for(auto& body:scene.bodies)body.detach();
    for(auto& m:scene.model)m.clear();
    canvas.close();
    scene.active=false;
    scene.colors=0;
}
static void tick(PlayerObject* p){
    auto* info=StageInfo::instance();
    if(!info||!enabled(campaign::levelKey(),info->area,info->zone)){
        if(scene.active)clear();
        return;
    }
    auto* mgr=ActorBgCollisionMgr::instance();
    if(!mgr)return;
    if(!scene.active){
        scene.active=true;
        scene.wind.reset();
        scene.last=frame;
    }
    const float x=p->position.x;
    scene.center=x;
    scene.colors=0;
    for(auto& b:scene.bodies)if(b.site&&!b.site->needed(x))b.detach();
    for(auto& c:caps){
        if(!c.needed(x))continue;
        scene.colors|=1u<<c.style;
        Body* vacant=nullptr;
        for(auto& b:scene.bodies){
            if(b.site==&c){vacant=nullptr;break;}
            if(!b.site)vacant=&b;
        }
        if(vacant)vacant->attach(c,mgr);
    }
    for(auto& b:scene.bodies)if(b.site)b.cap.line->execute();
}
static void paint(unsigned cell,const wii_flora::Quad& q,float z){
    if(canvas.issued>=24||cell>=9)return;
    const auto pt=[z](wii_flora::Point p){return Vec3f(p.x,p.y,z);};
    canvas.renderer->drawQuad(pt(q.bottomLeft),pt(q.bottomRight),
                              pt(q.topLeft),pt(q.topRight),canvas.uv(cell),
                              Vec2f(15.f/256,15.f/32),z);
    ++canvas.issued;
}
static void meadow(){
    if(!canvas.begin())return;
    if(scene.last!=frame){
        scene.last=frame;
        auto* state=*reinterpret_cast<void**>(0x005e75f0);
        bool beat=state&&reinterpret_cast<unsigned(*)(void*)>(0x004adb00)(state);
        bool cue=state&&reinterpret_cast<unsigned(*)(void*)>(0x004adb44)(state);
        scene.wind.advance(beat,cue);
    }
    canvas.color();
    unsigned i=0;
    for(auto& site:plants){
        ++i;
        float dx=float(site.x)-scene.center;
        if(dx < -512.f||dx > 512.f)continue;
        if(site.cell<=45||site.cell>=49)
            paint(site.cell<=45?site.cell-41:2,scene.wind.grass(site,i&3),-204.f);
        if(site.cell>=46){
            wii_flora::Quad stem,head;
            scene.wind.flower(site,i&1,stem,head);
            paint(5,stem,-202.f);
            paint(6+(site.cell-46)%3,head,-200.f);
        }
    }
    canvas.finish();
}
static void draw(bool active,float z){
    if(!active||!scene.active||!Renderer::instance())return;
    for(unsigned i=0;i<3;++i){
        if(!(scene.colors&(1u<<i)))continue;
        const auto& spec=meshes[i];
        auto& m=scene.model[i];
        if(!m.prepare(spec.name,spec.bytes,spec.count))continue;
        Mtx34 tr;
        for(unsigned a=0;a<3;++a)for(unsigned b=0;b<3;++b)
            tr.rows[a][b]=a==b?1.f:0.f;
        tr.rows[0][3]=spec.x;tr.rows[1][3]=-float(spec.y);tr.rows[2][3]=z-90.f;
        m.submit(tr);
    }
    meadow();
}
} // namespace wii_caps
