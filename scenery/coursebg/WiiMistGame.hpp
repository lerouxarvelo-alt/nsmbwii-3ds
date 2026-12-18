#pragma once
#include "WiiMist.hpp"
#include "WiiMistData.hpp"
#include "gfx/SimpleRenderer.h"
#include "course/Course.h"

namespace wii_mist {
static constexpr unsigned siteCount=sizeof(sites)/sizeof(sites[0]);
static_assert(sizeof(pixels)==128*128*2,"Expected a 128x128 RGBA4 mist atlas");
static Field field;
static bool running;
static View viewport(BgScrollMgr* camera) {
    return {camera->screenLeft,camera->screenTop,camera->screenRight,camera->screenBottom};
}
static void reset() {
    field.reset();
    running=false;
}

struct Scene {
    alignas(SimpleRenderer) unsigned char storage[sizeof(SimpleRenderer)];
    SimpleRenderer* renderer;
    QuadStorage buffers;
    unsigned char* atlas;
    bool init() {
        auto* manager=sead::HeapMgr::instance();
        auto* heap=manager?manager->getCurrentHeap():nullptr;
        if(!heap)return false;
        atlas=new(heap,128) unsigned char[sizeof(pixels)];
        if(!atlas)return false;
        unsigned address=nngxGetPhysicalAddr(atlas);
        if(!address){delete[] atlas;atlas=nullptr;return false;}
        copyBytes(atlas,pixels,sizeof(pixels));
        sead::TextureCtrGR page;
        page.width=128;
        page.height=128;
        page.physicalAddr=address;
        page.format=4;
        page.maxLodLevel=0;
        auto* streams=buffers.open(maxRendered);
        if(!streams){delete[] atlas;atlas=nullptr;return false;}
        renderer=new(storage) SimpleRenderer();
        renderer->initialize(streams,page,maxRendered);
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
        if(atlas)delete[] atlas;
        atlas=nullptr;
        reset();
    }
    void draw(bool playing,float depth) {
        if(!renderer)return;
        renderer->swapBuffers();
        auto* camera=BgScrollMgr::instance();
        if(!playing || !running || !camera)return;
        const float z=depth+52;
        const unsigned total=field.visible(viewport(camera),[this,z](const Puff& p,unsigned frame) {
            float u,v;
            p.corner(u,v);
            const float x=p.x+p.dx,y=p.y+p.dy;
            renderer->setColor(sead::Color4f(1,1,1,p.opacity/255.f));
            // Wii GX emits a diamond, with animated radius and corner angle.
            renderer->drawQuad(Vec3f(x-v,y+u,z),Vec3f(x-u,y-v,z),
                               Vec3f(x+u,y+v,z),Vec3f(x+v,y-u,z),
                               Vec2f((64*(frame%2)+.5f)/128,(64-64*(frame/2)+.5f)/128),
                               Vec2f(63.f/128,63.f/128),z);
        });
        if(total)renderer->draw();
    }
};
static Scene scene;

static void tick(PlayerObject* p,bool flight,bool air) {
    auto key=campaign::levelKey();
    auto* room=StageInfo::instance();
    auto* camera=BgScrollMgr::instance();
    if(!key || !room || !camera || !p){if(running)reset();return;}
    auto screen=viewport(camera);
    bool visible=false;
    for(const auto& site:sites) {
        if(site.level==key && site.area==room->area && site.zone==room->zone &&
           screen.intersects(site)){visible=true;break;}
    }
    if(!visible){if(running)reset();return;}
    if(!scene.renderer && !scene.init())return;
    running=true;
    field.update(key,room->area,room->zone,screen,
                 {p->position.x,p->position.y,flight?1.f:air?.3f:0.f},sites,siteCount);
}
}
