#pragma once
#include "WiiItem.hpp"
#include "WiiIceSolid.hpp"
#include "WiiIceSnakeData.hpp"
#if __has_include("WiiAmbientSounds.hpp")
#include "WiiAmbientSounds.hpp"
#endif

namespace wii_snake {
using campaign_item::ItemModel;
static Train train;
static Block blocks[poolSize];
static wii_surface::Solid supports[poolSize];
static ItemModel models[poolSize];

struct Reflection {
    alignas(SimpleRenderer) u8 storage[sizeof(SimpleRenderer)];
    u8* pixels;
    SimpleRenderer* renderer;
    void clear() {
        if(renderer) {
            dynamicgfx::finishDraws();
            renderer->~SimpleRenderer();
            renderer=nullptr;
        }
        if(pixels)delete[] pixels;
        pixels=nullptr;
    }
    void begin() {
        if(!renderer) {
            auto* mgr=sead::HeapMgr::instance();
            auto* heap=mgr?mgr->getCurrentHeap():nullptr;
            if(!heap)return;
            pixels=new(heap,128) u8[sizeof(shine)];
            if(!pixels)return;
            auto addr=nngxGetPhysicalAddr(pixels);
            if(!addr){clear();return;}
            copyBytes(pixels,shine,sizeof(shine));
            sead::TextureCtrGR tex;
            tex.width=64;tex.height=64;tex.format=4;tex.maxLodLevel=0;
            tex.physicalAddr=addr;
            renderer=::new(storage) SimpleRenderer();
            renderer->initialize(heap,tex,poolSize);
            renderer->setRenderLayer(SimpleRenderer::RenderLayer::cTranslucent);
        }
        renderer->swapBuffers();
    }
    void add(const Block& b,float x,float z) {
        if(!renderer)return;
        bool idle=train.phase==Phase::Idle;
        float value=idle?create[train.elapsed%75]/255.f:ridden[b.age<10?b.age:10]/255.f;
        unsigned f=train.elapsed%200;
        if(f>=20)return;
        f=f*16/20;
        renderer->setColor(sead::Color4f(.6f,1,1,value*.19f));
        renderer->drawQuad(Vec3f(x,-b.y,z-6),Vec2f(16,16),
           Vec2f(((f%4)*16+.5f)/64,(48-(f/4)*16+.5f)/64),
           Vec2f(15.f/64,15.f/64),Vec3i(0,0,0),Vec3f(1,1,1),z-6);
    }
};
static Reflection reflection;

static void fetch(ResourceMgr* mgr) {
    if(campaign::levelKey()==0x0318)
        ItemModel::load(mgr,"WiiIceTrain","Item/WiiIceTrain");
}
static void unload(ResourceMgr* mgr) {
    ItemModel::release(mgr,"WiiIceTrain");
}
static void reset() {
    for(auto& b:supports)b.clear();
    for(auto& b:blocks)b={};
    train={};
}
static void clear() {
    reset();
    reflection.clear();
    for(auto& m:models)m.clear();
}
static const Route* route() {
    if(campaign::levelKey()!=0x0318)return nullptr;
    auto* room=StageInfo::instance();
    if(!room || room->area)return nullptr;
    for(auto& r:routes)if(r.zone==room->zone)return &r;
    return nullptr;
}

static void tick(PlayerObject* p,const ice::Player& in,const outfit::Contact& contact) {
    auto* path=route();
    if(path!=train.route) {
        reset();
        if(path)train.start(*path);
    }
    if(!path || !p)return;
    const auto& b=in.body;
    auto& start=path->nodes[0];
    if(train.phase==Phase::Idle && b.x<start.x-320)return;
    if(train.phase==Phase::Idle && !contact.blocked && contact.floor &&
       ice::absval(b.y+start.y-8)<3 && b.x>start.x-8-b.r &&
       b.x<path->nodes[path->links-1].x+8+b.r)train.ride();
    bool changed=train.advance();
#ifdef WII_SNAKE_SOUND
    if(changed) {
        auto node=train.link(path->links/2);
        playSfx(wii_ambient::SnakeBlock,Vec3f(node.x,-node.y,p->position.z),false);
    }
#else
    (void)changed;
#endif
    // Retain an interior cell in place as the two moving guides pass it.
    // A recycled rear cell must not carry a rider to the front of the train.
    for(unsigned i=0;i<poolSize;++i) {
        auto link=train.link(i);
        unsigned j=(train.step+i)%poolSize;
        auto& s=supports[j];
        if(!link.active || !link.solid || blocks[j].index!=link.index)s.clear();
        if(link.active && link.solid)s.move(link.x,-link.y,p->position.z,p->layer,8,8);
        blocks[j]=link;
    }
#ifdef TWIN_DEBUG
    if(changed || !(train.elapsed%120))campaign::trace("ice-train",unsigned(train.phase),train.step,
                                         unsigned(b.x),unsigned(-b.y));
#endif
}

template<class Surfaces> static void read(Surfaces& out) {
    if(!train.route || train.route->zone!=1)return;
    for(auto& b:blocks)if(b.active && b.solid && out.count<48) {
        out.tops[out.count++]={b.x,b.y-8,8};
        if(!out.tail || b.x<out.tail)out.tail=b.x;
    }
}

static void draw(bool playing,float z) {
    if(!playing || !train.route || train.route!=route() || !Renderer::instance())return;
    auto* camera=BgScrollMgr::instance();
    if(!camera)return;
    unsigned used=0;
    reflection.begin();
    for(auto& b:blocks) {
        if(!b.active || ice::absval(b.x-camera->screenCenterX)>camera->screenWidth*.5f+13 ||
           -b.y<camera->screenBottom-12 || -b.y>camera->screenTop+12)continue;
        auto& model=models[used++];
        if(!model.prepare("WiiIceTrain",bytes,vertices))continue;
        Mtx34 m;
        for(int i=0;i<3;++i)for(int j=0;j<3;++j)m.rows[i][j]=i==j;
        m.rows[0][3]=b.x+train.shake();m.rows[1][3]=-b.y;m.rows[2][3]=z-12;
        model.submit(m,.84f);
        reflection.add(b,m.rows[0][3],z);
    }
    if(used && reflection.renderer && train.elapsed%200<20)
        reflection.renderer->draw();
}
} // namespace wii_snake
