#pragma once
#include "WiiIcicleData.hpp"

namespace wii_icicle {
struct Burst {
    float x,y;
    unsigned age;
    bool big;
};
struct Effects {
    alignas(SimpleRenderer) u8 storage[sizeof(SimpleRenderer)];
    SimpleRenderer* renderer;
    u8* pixels;
    Burst scatter[5];
    unsigned next,submitted;
    bool init() {
        auto* mgr=sead::HeapMgr::instance();
        auto* heap=mgr?mgr->getCurrentHeap():nullptr;
        if(!heap)return false;
        pixels=new(heap,128) u8[sizeof(frames)];
        if(!pixels)return false;
        const u32 addr=nngxGetPhysicalAddr(pixels);
        if(!addr){delete[] pixels;pixels=nullptr;return false;}
        copyBytes(pixels,frames,sizeof(frames));
        sead::TextureCtrGR tex;
        tex.width=128;tex.height=64;
        tex.physicalAddr=addr;
        tex.format=4;tex.maxLodLevel=0;
        renderer=new(storage) SimpleRenderer();
        renderer->initialize(heap,tex,64);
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
        for(auto& b:scatter)b={};
        next=0;
    }
    void impact(float x,float y,bool big) {
        scatter[next]={x,y,1,big};
        if(++next==5)next=0;
    }
    void tick() {
        for(auto& b:scatter)if(b.age && ++b.age>20)b.age=0;
    }
    void begin() {
        submitted=0;
        if(renderer || init())renderer->swapBuffers();
    }
    void put(unsigned tile,float x,float y,float z,float size,float alpha) {
        if(!renderer || submitted>=64 || alpha<=0)return;
        renderer->setColor(sead::Color4f(.82f,1,1,alpha));
        renderer->drawQuad(Vec3f(x,y,z),Vec2f(size,size),
            Vec2f(((tile%8)*16+.5f)/128,(48-(tile/8)*16+.5f)/64),
            Vec2f(15.f/128,15.f/64),Vec3i(0,0,0),Vec3f(1,1,1),z);
        ++submitted;
    }
    void drip(unsigned timer,float x,float y,float z,float scale) {
        // Wm_ob_icicle emits from the animation's end joint. The
        // offsets vary by position so adjacent drops do not synchronize.
        unsigned salt=unsigned(x)*13u;
        unsigned t=(timer+salt)%dripPeriod;
        if(t>=dripLife+salt%25-12)return;
        float age=t>8?float(t-8):0;
        float fade=t<5?t*.2f:1.f;
        put(0,x,y-1-.5f*acceleration*age*age,z+4,2*dripSize*scale,fade);
    }
    void finish(float z) {
        if(!renderer)return;
        for(const auto& b:scatter)if(b.age) {
            const float t=b.age;
            float spread=b.big?2.f:1.f;
            if(b.big)for(int k=-1;k<=1;++k)
                put(11+b.age*8/20,b.x+spread*k*(2+t*.24f),b.y+t*.36f,z-1,
                    12+t*.35f,.8f-t*.04f);
            // Small impacts scatter four solid pieces. Both sizes also
            // use Wm_ob_cmnboxgrain, the last smoke texture, for powder.
            if(!b.big)for(int k=0;k<4;++k) {
                float side=(k&1)?1.f:-1.f;
                float vx=k<2?1.26f:.73f;
                float vy=k<2?1.25f:2.f;
                put(20+(k%3)*4+((b.age/3+k)&3),
                    b.x+side*(2+t*vx),b.y+t*(vy-.12f*t),z+1,
                    7.f+(k%3)*2.f,b.age<14?1.f:(20-b.age)/6.f);
            }
            if(b.age<=15)for(int k=-1;k<=1;k+=2)
                put(19,b.x+spread*k*t*.53f,b.y+t*.44f,z,
                    (b.big?6.f:8.f)+t*.12f,.7f-t*.045f);
            if(b.age<=15)for(int k=-2;k<=2;++k) {
                float lift=1.7f-(k*k)*.22f;
                put(1+b.age*9/15,b.x+spread*k*t*.48f,b.y+t*lift-t*t*.048f,
                    z+1,(b.big?14.f:20.f)-t*.38f,1.f-t*.05f);
            }
        }
        if(submitted)renderer->draw();
    }
};
static Effects fx;
} // namespace wii_icicle
