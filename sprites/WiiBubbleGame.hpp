#pragma once
#include "WiiBubble.hpp"
#include "WiiBubbleData.hpp"

namespace wii_bubbles {
constexpr unsigned ballCount=sizeof(balls)/sizeof(balls[0]);
constexpr unsigned coinCount=sizeof(coins)/sizeof(coins[0]);
static Motion motion[ballCount];
static Region regions[ballCount];
static bool active;
static unsigned clock;

static bool ownsSplash;
static void fetch(ResourceMgr* mgr) {
    // The Gold water sprite normally requests the splash model. There
    // is no global waterline in 7-2, but DiveInWater still needs it.
    if(campaign::levelKey()!=waterKey || !mgr || mgr->getResource("ef_dive"))return;
    ownsSplash=mgr->loadFile2("Map_obj/ef_dive",0x20000,0x30000,0x20000,false,
                   *reinterpret_cast<const sead::SafeString*>(0x006032f0));
}

static void unload(ResourceMgr* mgr) {
    if(ownsSplash && mgr && mgr->getResource("ef_dive"))mgr->unloadFile("Map_obj/ef_dive");
    ownsSplash=false;
}

static void reset() {
    active=false;
    clock=0;
    for(unsigned i=0;i<ballCount;++i)motion[i].start(balls[i]);
}

static bool query(float x,float y,float* surface) {
    if(!active)return false;
    for(const auto& region:regions)
        if(region.contains(x,y,surface))return true;
    return false;
}

static bool atSurface(const Vec3f& pos,float& level) {
    if(!active)return false;
    for(const auto& region:regions)
        if(region.nearSurface(pos.x,pos.y,level))return true;
    return false;
}

static bool slideLevel(const Vec3f& pos,float& level) {
    if(atSurface(pos,level))return true;
    auto* map=TileMgr::instance;
    if(!map || map->liquidType!=TileMgr::LIQUID_TYPE_WATER)return false;
    level=map->liquidLevel;
    return true;
}

// Gold ActorBgCollisionCheck::checkWater. The branch below also covers
// the player's own swimming and splash tests. Keep the original liquid
// type and surface semantics anywhere outside a live water volume.
mw_b(0x002182A4)
u8 checkWater(float* level,const Vec3f& point) {
    if(query(point.x,point.y,level))return TileMgr::LIQUID_TYPE_WATER;
    auto* m=TileMgr::instance;
    if(!m || !m->liquidType || point.y>m->liquidLevel)return 0;
    if(level)*level=m->liquidLevel;
    return static_cast<u8>(m->liquidType);
}

struct Scene {
    alignas(SimpleRenderer) unsigned char storage[sizeof(SimpleRenderer)];
    SimpleRenderer* renderer;
    QuadStorage buffers;
    u8* pixels;
    bool init() {
        auto* mgr=sead::HeapMgr::instance();
        auto* heap=mgr?mgr->getCurrentHeap():nullptr;
        if(!heap)return false;
        pixels=new(heap,128) u8[sizeof(frames)];
        if(!pixels)return false;
        u32 address=nngxGetPhysicalAddr(pixels);
        if(!address) {
            delete[] pixels;
            pixels=nullptr;
            return false;
        }
        copyBytes(pixels,frames,sizeof(frames));
        sead::TextureCtrGR texture;
        texture.width=256;
        texture.height=128;
        texture.physicalAddr=address;
        texture.format=4;
        texture.maxLodLevel=0;
        auto* streams=buffers.open(16);
        if(!streams){delete[] pixels;pixels=nullptr;return false;}
        renderer=new(storage) SimpleRenderer();
        renderer->initialize(streams,texture,16);
        renderer->setRenderLayer(SimpleRenderer::RenderLayer::cTranslucent);
        return true;
    }
    void clear() {
        if(renderer) {
            dynamicgfx::finishDraws();
            renderer->~SimpleRenderer();
            buffers.release();
            renderer=nullptr;
        }
        if(pixels)delete[] pixels;
        pixels=nullptr;
    }
    void draw(bool playing,float z) {
        if(!renderer)return;
        renderer->swapBuffers();
        auto* camera=BgScrollMgr::instance();
        if(!playing || !active || !camera)return;
        unsigned visible=0;
        for(unsigned i=0;i<ballCount && visible<16;++i) {
            const auto& volume=regions[i];
            if(ice::absval(camera->screenCenterX-volume.x)>320 ||
               ice::absval(camera->screenCenterY-volume.y)>230)continue;
            const unsigned frame=(clock/9+i)%8;
            const float depth=z+16;
            renderer->setColor(sead::Color4f(1,1,1,.93f));
            renderer->drawQuad(Vec3f(volume.x,volume.y,depth),
                Vec2f(volume.rx*2.06f,volume.ry*2.06f),
                Vec2f(((frame%4)*64+.5f)/256,(64-(frame/4)*64+.5f)/128),
                Vec2f(63.f/256,63.f/128),Vec3i(0,0,0),Vec3f(1,1,1),depth);
            ++visible;
        }
        if(visible)renderer->draw();
    }
};
static Scene scene;

static void tick() {
    if(campaign::levelKey()!=waterKey) {
        if(active)reset();
        return;
    }
    auto* mgr=CourseActorMgr::instance();
    if(!mgr || (!scene.renderer && !scene.init()))return;
    if(!active)reset();
    ++clock;
    for(unsigned i=0;i<ballCount;++i) {
        motion[i].advance(balls[i]);
        regions[i].place(balls[i],motion[i]);
    }
    active=true;
    // The stage remains playable with this module disabled. Only the
    // marked trampoline actors in the converted course are replaced.
    auto* a=mgr->searchByProfileId(ProfileId::TrplnKinoko);
    for(unsigned n=0;a && n<ballCount;++n) {
        auto* next=mgr->searchByProfileId(ProfileId::TrplnKinoko,a);
        if((a->spriteData2&0xffff0000u)==platformTag && !a->isDeleteRequested())
            a->requestDelete();
        a=next;
    }
    a=mgr->searchByProfileId(ProfileId::ActorCoin);
    for(unsigned n=0;a && n<128;++n,a=mgr->searchByProfileId(ProfileId::ActorCoin,a)) {
        if((a->spriteData2&0xffff0000u)!=coinTag || a->isDeleteRequested())continue;
        const unsigned index=a->spriteData2&0xffffu;
        if(index>=coinCount)continue;
        const Binding& coin=coins[index];
        const Ball& ball=balls[coin.owner];
        const Motion& m=motion[coin.owner];
        a->position.x=coin.x+m.dx(ball);
        a->position.y=coin.y+m.dy(ball);
    }
}
}
