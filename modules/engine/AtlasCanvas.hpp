#pragma once
#include "course/BsArea.h"
#include "course/Course.h"
#include "gfx/SimpleRenderer.h"
#include "QuadStorage.hpp"
#include "sead/basis/seadNew.h"
#include "sead/heap/seadHeapMgr.h"
#include "nn/gx.h"
#include "Copy.hpp"
extern "C" u32 nngxGetPhysicalAddr(const void*);
// Read into the existing GPU-visible allocation once per room. Retain no
// handle or staging copy after initialization. Width, height and cell size
// distinguish the three sheet types even when two byte lengths are equal.
namespace atlas_io {
inline bool read(const wchar_t* path,u8* dest,unsigned height,unsigned side) {
    void* file=nullptr;
    if(::TryOpenFile(&file,path,1).isFailure())return false;
    s64 length=0;
    s32 got=0;
    u32 head[4]={};
    const unsigned bytes=512*height;
    bool ok=::TryGetFileSize(&length,file).isSuccess() && length==sizeof(head)+bytes &&
        ::TryReadFile(&got,file,0,head,sizeof(head)).isSuccess() && got==sizeof(head) &&
        head[0]==0x31544853 && head[1]==256 && head[2]==height && head[3]==side &&
        ::TryReadFile(&got,file,sizeof(head),dest,bytes).isSuccess() && got==s32(bytes);
    reinterpret_cast<void(*)(void*)>(0x1400e4)(file);
    return ok;
}
}
// One upload per visit, followed by quads in a bounded command buffer.
// Tile size is explicit so multiple scenes can share this implementation.
template<unsigned side,unsigned capacity,const wchar_t* atlas,unsigned height=128>
struct AtlasCanvas {
    static constexpr unsigned columns=256/side,rows=height/side,bytes=512*height;
    static_assert(side==16||side==32,"tile size");
    static_assert(height==32||height==128||height==512,"atlas height");
    alignas(SimpleRenderer) unsigned char memory[sizeof(SimpleRenderer)];
    SimpleRenderer* renderer;
    QuadStorage buffers;
    unsigned char* pixels;
    unsigned issued;
    bool begin(){
        if(!renderer){
            // Missing or incompatible overlays stay disabled until close().
            if(issued==~0u)return false;
            auto* mgr=sead::HeapMgr::instance();
            auto* heap=mgr?mgr->getCurrentHeap():nullptr;
            if(!heap)return false;
            pixels=new(heap,128) u8[bytes];
            if(!pixels)return false;
            auto address=nngxGetPhysicalAddr(pixels);
            if(!address || nngxGetPhysicalAddr(pixels+bytes-1)!=address+bytes-1 ||
               !atlas_io::read(atlas,pixels,height,side)){
                delete[] pixels;
                pixels=nullptr;
                issued=~0u;
                return false;
            }
            sead::TextureCtrGR tex;
            tex.width=256;tex.height=height;
            tex.physicalAddr=address;
            tex.format=4;tex.maxLodLevel=0;
            auto* streams=buffers.open(capacity);
            if(!streams){delete[] pixels;pixels=nullptr;return false;}
            renderer=new(memory) SimpleRenderer();
            renderer->initialize(streams,tex,capacity);
            renderer->setRenderLayer(SimpleRenderer::RenderLayer::cTranslucent);
        }
        renderer->swapBuffers();
        issued=0;
        return true;
    }
    void close(){
        if(renderer){
            dynamicgfx::finishDraws();
            renderer->~SimpleRenderer();
            buffers.release();
            renderer=nullptr;
        }
        if(pixels)delete[] pixels;
        pixels=nullptr;
        issued=0;
    }
    void color(float r=1,float g=1,float b=1,float a=1) {
        renderer->setColor(sead::Color4f(r,g,b,a));
    }
    static Vec2f uv(int cell) {
        return Vec2f(((cell%columns)*side+.5f)/256.f,((rows-1-cell/columns)*side+.5f)/height);
    }
    void tile(int cell,float x,float y,float z,float width,float tall,float yaw=0,bool flip=false) {
        if(issued>=capacity||width<.1f||tall<.1f||cell<0||unsigned(cell)>=columns*rows)return;
        const float u=width*.5f,v=tall*.5f;
        renderer->drawQuad(Vec3f(x-u,y-v,z-yaw),Vec3f(x+u,y-v,z+yaw),
                           Vec3f(x-u,y+v,z-yaw),Vec3f(x+u,y+v,z+yaw),
                           Vec2f(uv(cell).x+(flip?(side-1.f)/256:0.f),uv(cell).y),
                           Vec2f((flip?-1.f:1.f)*(side-1.f)/256,(side-1.f)/height),z);
        ++issued;
    }
    void line(float x1,float y1,float x2,float y2,float z,float size,const sead::Color4f& ink) {
        if(issued>=capacity||(x1==x2&&y1==y2))return;
        renderer->drawLine(Vec3f(x1,y1,z),Vec3f(x2,y2,z),ink,uv(31),
                           Vec2f((side-1.f)/256,(side-1.f)/height),size,z);
        ++issued;
    }
    void finish(){
        if(issued)renderer->draw();
    }
};
