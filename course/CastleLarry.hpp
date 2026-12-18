#pragma once
#include "WiiLarryFloor.hpp"
#include "WiiLarryGate.hpp"
#include "WiiLarryJump.hpp"
#include "CastleArt.hpp"
#include "CastleAudio.hpp"
#include "gfx/SimpleRenderer.h"

// World 1 castle. The rider and broom have independent CastleA tracks
// in the same coordinate system. The shorter CastleB tracks loop during
// the two spell passes. No actor pointers survive a room change.
namespace castle_larry {
using campaign_item::RigidModel;
using namespace castle_art;
enum : unsigned { watch=500, right=307, left=448, travel=88, light=377, fade=57 };
struct Pass {
    float x, y, dir;
    unsigned clip, time;
    bool place(unsigned t,unsigned start,float d) {
        if(t<start || t>=start+travel)return false;
        const float offset=float(t-start)-44.f;
        x=672.f+d*offset*6.86f;
        y=-371.f+offset*offset*.023f;
        dir=d; clip=1; time=t-start;
        return true;
    }
    bool fly(unsigned t) {
        if(t<283u) {
            x=744.f; y=-374.f; dir=-1.f; clip=0; time=t;
            return true;
        }
        return place(t,right,1.f) || place(t,left,-1.f);
    }
};

struct Magic {
    alignas(SimpleRenderer) u8 storage[sizeof(SimpleRenderer)];
    SimpleRenderer* renderer;
    QuadStorage buffers;
    u8* page;
    unsigned used;
    bool open() {
        if(renderer)return true;
        auto* mgr=sead::HeapMgr::instance();
        auto* heap=mgr ? mgr->getCurrentHeap() : nullptr;
        if(!heap)return false;
        page=new(heap,128) u8[sizeof(magicTex)];
        if(!page)return false;
        const u32 addr=nngxGetPhysicalAddr(page);
        if(!addr){delete[] page;page=nullptr;return false;}
        for(unsigned i=0;i<sizeof(magicTex);++i)page[i]=magicTex[i];
        sead::TextureCtrGR tex;
        tex.width=64;tex.height=64;tex.physicalAddr=addr;
        tex.format=4;tex.maxLodLevel=0;
        auto* streams=buffers.open(256);
        if(!streams){delete[] page;page=nullptr;return false;}
        renderer=new(storage) SimpleRenderer();
        renderer->initialize(streams,tex,256);
        renderer->setRenderLayer(SimpleRenderer::RenderLayer::cAdditive);
        return true;
    }
    void close() {
        if(renderer) {
            dynamicgfx::finishDraws();
            renderer->~SimpleRenderer();
            buffers.release();
            renderer=nullptr;
        }
        if(page)delete[] page;
        page=nullptr;
    }
    void quad(unsigned tile,float x,float y,float size,float alpha,unsigned color) {
        if(used>=256 || x<427.f || x>917.f || y< -554.f || y> -281.f || alpha<=0)return;
        const auto* c=colors[color&31u];
        const float base=tile==1?.69f:.15f;
        const float scale=(1.f-base)/255.f;
        renderer->setColor(sead::Color4f(base+c[0]*scale,base+c[1]*scale,base+c[2]*scale,alpha));
        renderer->drawQuad(Vec3f(x,y,205),Vec2f(size,size),
            Vec2f(((tile%2)*32+.5f)/64,(32-(tile/2)*32+.5f)/64),
            Vec2f(31.f/64,31.f/64),Vec3i(0,0,0),Vec3f(1,1,1),205.f);
        ++used;
    }
    // Recover the position of each emission from the same clock as the
    // broom. No particles are left behind across a pause, retry or death.
    void draw(unsigned frame,unsigned start,float dir) {
        if(frame<start || frame>=start+travel+100)return;
        for(unsigned age=0;age<100 && age<=frame-start;++age) {
            Pass p;
            if(!p.place(frame-age,start,dir))continue;
            const unsigned hash=(frame-age)*2654435761u;
            const float t=float(age);
            const float x=p.x-dir*(21.f-.35f*t);
            const float y=p.y+16.f-.031f*t*t;
            const float opacity=1.f-t*.01f;
            unsigned color=age/2;
            if(y>=-510.f) {
                quad(0,x,y,44.f,.61f*opacity,color);
                quad(2,x,y,53.f,.68f*opacity,color);
            }
            const float spread=10.f+.53f*t;
            for(unsigned j=0;j<2;++j) {
                unsigned seed=(hash>>(j*16));
                const float dx=(float(seed&255u)/128.f-1.f)*spread;
                const float dy=(float((seed>>8)&255u)/128.f-1.f)*spread;
                const float pulse=float((age+seed)&7u)*.72f;
                quad(1,x+dx,y+dy,5.f+pulse,opacity,color);
            }
        }
    }
};
static RigidModel mage,broom;
static Magic magic;
static Pass queued;
static bool loaded,pending,started,playing;
static unsigned clock;
static void fetch(ResourceMgr* mgr) {
    if(loaded || !mgr || campaign::levelKey()!=0x118u)return;
    RigidModel::load(mgr,"WiiCastleMage","Item/WiiCastleMage");
    RigidModel::load(mgr,"WiiCastleBroom","Item/WiiCastleBroom");
    loaded=true;
}
static void clear() {
    pending=started=playing=false;
    larry_jump::series={};
    clock=0;
    magic.close();
    mage.clear();
    broom.clear();
}
static void unload(ResourceMgr* mgr) {
    if(!loaded)return;
    pending=loaded=false;
    RigidModel::release(mgr,"WiiCastleMage");
    RigidModel::release(mgr,"WiiCastleBroom");
}
static void begin() {
    if(started)return;
    started=true;
    clock=0;
}
static void tick(PlayerObject* owner) {
    if(!started || playing || !larry_floor::active())return;
    castle_audio::tick(owner,clock);
    ++clock;
    if(clock>=light)larry_floor::glow(float(clock-light)/fade);
}
static void fight() {
    if(!started || playing)return;
    playing=true;
    larry_floor::release();
}
static void draw() {
    if(!loaded || !started || playing || !larry_floor::active() || !Renderer::instance())return;
    if(clock>=right && clock<left+travel+100 && magic.open()) {
        magic.renderer->swapBuffers();
        magic.used=0;
        magic.draw(clock,right,1.f);
        magic.draw(clock,left,-1.f);
        if(magic.used)magic.renderer->draw();
    }
    if(!queued.fly(clock))return;
    if(!mage.prepare("WiiCastleMage",Mage::bytes,Mage::count) ||
       !broom.prepare("WiiCastleBroom",Broom::bytes,Broom::count))return;
    pending=true;
    Mtx34 m;
    m.rows[0][0]=0; m.rows[0][1]=0; m.rows[0][2]=queued.dir; m.rows[0][3]=queued.x;
    m.rows[1][0]=0; m.rows[1][1]=1; m.rows[1][2]=0; m.rows[1][3]=queued.y;
    m.rows[2][0]=-queued.dir; m.rows[2][1]=0; m.rows[2][2]=0; m.rows[2][3]=184.f;
    mage.submit(m);
    broom.submit(m);
}
template<unsigned Joints,unsigned Count>
static void skin(RigidModel& m,unsigned bytes,unsigned start,const Vertex (&mesh)[Count],
                 const Clip& c,const short (*poses)[12]) {
    if(!m.object || !m.valid(bytes,Count) || start>bytes-Count*36u)return;
    const unsigned phase=(queued.time%c.ticks)*c.steps;
    const unsigned first=(c.start+phase/c.ticks)*Joints;
    const float k=float(phase%c.ticks)/c.ticks;
    float matrix[Joints][12];
    for(unsigned j=0;j<Joints;++j)for(int i=0;i<12;++i) {
        float a=poses[first+j][i],b=poses[first+j+Joints][i];
        matrix[j][i]=(a+(b-a)*k)*((i&3)==3?1.f/32:1.f/4096);
    }
    auto* out=reinterpret_cast<float*>(m.src+start);
    for(const auto& v:mesh) {
        const auto* bone=matrix[v.bone];
        for(int i=0;i<3;++i) {
            const auto* r=bone+4*i;
            out[i]=(r[0]*v.p[0]+r[1]*v.p[1]+r[2]*v.p[2])*(1.f/256)+r[3];
            out[i+3]=(r[0]*v.n[0]+r[1]*v.n[1]+r[2]*v.n[2])*(1.f/127);
        }
        out+=9;
    }
}
static void commit() {
    if(!pending)return;
    pending=false;
    skin<Mage::joints>(mage,Mage::bytes,Mage::start,Mage::mesh,Mage::motions[queued.clip],Mage::poses);
    skin<Broom::joints>(broom,Broom::bytes,Broom::start,Broom::mesh,Broom::motions[queued.clip],Broom::poses);
}
} // namespace castle_larry
