#pragma once
#include "WiiStorm.hpp"
#include "WiiStormData.hpp"
#if __has_include("WiiAmbientSounds.hpp")
#include "WiiAmbientSounds.hpp"
#endif

namespace wii_storm {
static Weather weather;
static Drift drift;
static bool active;

static void reset() {
    active=false;
    weather.reset();
    drift={};
}

static void tick(PlayerObject* p,const outfit::Contact& contact) {
    auto* room=StageInfo::instance();
    if(!room || !relevant(campaign::levelKey(),room->area,p->position.x)) {
        if(active)reset();
        return;
    }
    if(!active) {
        reset();
        active=true;
    }
    const float wind=weather.advance(flags);
#ifdef WII_AMBIENT_SOUNDS
    // The Wii sound uses a continuously updated input variable. The
    // warning passes 100, and a full-strength 2-4 gust passes 600.
    playSfxWhileCalled(wii_ambient::Wind,p->getId(),
                       Vec2f(p->position.x,p->position.y),s16(1000*ice::absval(wind)));
#endif
    if(contact.swim || contact.blocked) {
        drift={};
        return;
    }
    float speed=p->speedX;
    drift.advance(wind,contact.floor,p->key.buttonsHeld&PlayerKey::BUTTON_DOWN,
                  contact.left,contact.right,speed);
    if(speed!=p->speedX)p->speedX=p->speed.x=speed;
    // Gold resolves the platform delta through its normal wall and
    // ceiling probes. No teleport or bypass of movement collision.
    p->posDelta.x+=drift.velocity;
}

struct Scene {
    alignas(SimpleRenderer) unsigned char storage[sizeof(SimpleRenderer)];
    SimpleRenderer* renderer;
    u8* pixels;
    bool init() {
        auto* mgr=sead::HeapMgr::instance();
        auto* heap=mgr?mgr->getCurrentHeap():nullptr;
        if(!heap)return false;
        pixels=new(heap,128) u8[sizeof(frames)];
        if(!pixels)return false;
        u32 addr=nngxGetPhysicalAddr(pixels);
        if(!addr) {
            delete[] pixels;
            pixels=nullptr;
            return false;
        }
        copyBytes(pixels,frames,sizeof(frames));
        sead::TextureCtrGR tex;
        tex.width=128;
        tex.height=64;
        tex.physicalAddr=addr;
        tex.format=4;
        tex.maxLodLevel=0;
        renderer=new(storage) SimpleRenderer();
        renderer->initialize(heap,tex,32);
        renderer->setRenderLayer(SimpleRenderer::RenderLayer::cTranslucent);
        return true;
    }
    void clear() {
        if(renderer) {
            dynamicgfx::finishDraws();
            renderer->~SimpleRenderer();
            renderer=nullptr;
        }
        if(pixels)delete[] pixels;
        pixels=nullptr;
    }
    void draw(bool playing,float z) {
        if(!playing || !active || weather.level<.015f) {
            if(renderer)renderer->swapBuffers();
            return;
        }
        auto* camera=BgScrollMgr::instance();
        if(!camera || (!renderer && !init()))return;
        renderer->swapBuffers();
        const float x=camera->screenCenterX,y=camera->screenCenterY;
        for(int i=0;i<24;++i) {
            // Different depths and staggered frame phases break up the
            // six-frame loop. Coordinates wrap outside the visible area.
            const float travel=weather.travel*(1.f+.25f*(i%4));
            float dx=(i*169)%420+travel;
            dx-=420*int(dx/420);
            float dy=float((i*97)%220)-110;
            const float size=24.f+(i*13)%47;
            const float px=x+dx-210;
            const float py=y+dy+art::Painter::wave(weather.ticks+i*17)*4;
            const float depth=z+((i%3)?-8:12);
            const unsigned frame=(weather.ticks+5*i)%6;
            const float alpha=weather.level*(.25f+.09f*(i%5));
            renderer->setColor(sead::Color4f(1,.91f,.72f,alpha));
            renderer->drawQuad(Vec3f(px,py,depth),Vec2f(size,size*(i%3?.36f:.2f)),
                Vec2f(((frame%4)*32+.5f)/128,(32-(frame/4)*32+.5f)/64),
                Vec2f(31.f/128,31.f/64),Vec3i(0,0,0),Vec3f(1,1,1),depth);
        }
        renderer->draw();
    }
};
static Scene scene;
} // namespace wii_storm
