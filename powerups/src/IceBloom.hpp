#pragma once
#include "Copy.hpp"
#include "gfx/Renderer.h"
#include "sys/ResourceMgr.h"
#include "IceCore.hpp"
extern "C" u32 nngxGetPhysicalAddr(const void*);

namespace bloom {
// Recolour two ETC1 sub-blocks without changing their intensity tables,
// pixel selectors, or the other three regions of the native material.
inline int delta(unsigned v) {return (v&4)?int(v&7)-8:int(v&7);}
inline int base(unsigned x,int diff,int i) {
    if(!diff) return ((x>>(4-4*i))&15)*17;
    unsigned y=(x>>3)+i*delta(x);
    return (y<<3)|(y>>2);
}
inline unsigned nibble(int n) {return n<0?0:n>=255?15:(n+8)/17;}
inline void chill(u8* etc) {
    for(int y=0;y<16;++y) for(int x=8;x<16;++x) {
        int block=(y/2*16+x/2)*4+(y&1)*2+(x&1);
        auto* t=etc+8*block;
        unsigned r=0,g=0,b=0;
        for(int i=0;i<2;i++) {
            const int h=base(t[7],t[4]&2,i), w=base(t[6],t[4]&2,i);
            const int l=base(t[5],t[4]&2,i);
            // Red outer rim becomes marine blue. Warm highlights go cyan.
            r=(r<<4)|nibble(l+(w>160?(w-160)/3:0));
            g=(g<<4)|nibble(36+(9*w+h)/10);
            b=(b<<4)|nibble(h+24+w/8);
        }
        t[4]&=~2;
        t[5]=b; t[6]=g; t[7]=r;
    }
}

struct Bloom {
    AnimModelBase* model;
    u8* view;
    alignas(HeapAllocator) u8 storage[sizeof(HeapAllocator)];

    // The pointers below are specific to the hash-checked US Gold resource.
    // Distinct model/material commands keep regular Fire Flowers red even
    // if both pickups are on screen. No game graphics are stored in the mod.
    bool make(sead::Heap* heap) {
        if(model) return true;
        if(!heap || !ResourceMgr::instance || !ActorHeap) return false;
        auto* res=ResourceMgr::instance->getResource("I_fireflower");
        if(!res || !res->binaryData) return false;
        const u8* src=res->binaryData;
        const auto read=[&](int k) {return *reinterpret_cast<const u32*>(src+k);};
        if(read(0)!=0x58464743 || read(12)!=0x7a00 || read(0x184)!=0x4c444d43 ||
           read(0x3428)!=0x4d4e4143 || read(0xc34)!=0x424f5854 ||
           read(0xc64)!=12 || read(0xc74)!=0x1000 || read(0xc78)!=0x5d88 ||
           !read(0x6f8)) return false;
        // Only the 4 KiB colour texture needs a private copy.
        view=new(heap,128) u8[4096];
        if(!view) return false;
        u32 physical=nngxGetPhysicalAddr(view);
        if(!physical || (physical&127)) {clear();return false;}
        copyBytes(view,src+0x6a00,4096);
        chill(view);
        auto* alloc=new(storage) HeapAllocator();
        alloc->link(ActorHeap);
        auto m=nw::gfx::res::ResModel(src+0x180);
        auto wait=nw::anim::res::ResAnim(src+0x3428);
        auto* buf=static_cast<u8*>(::operator new(64,ActorHeap,4));
        if(!buf) {clear();return false;}
        // Same two animation slots and buffer flags as FireFlower::createModel.
        using Construct=AnimModelBase*(*)(void*,int,void*,int,void*,int,void*);
        model=reinterpret_cast<Construct>(0x28a880)(buf,1,buf+56,1,buf+60,0,buf+64);
        model->setup(&m,&wait,alloc,res,res,nw::gfx::Model::BufferOption(0x834));
        auto* mesh=model->getGfxWrapper()->getModel();
        if(!mesh || mesh->GetMaterialCount()!=1) {clear();return false;}
        auto* mat=mesh->GetMaterial(0);
        if(!mat) {clear();return false;}
        auto& privateMat=mat->GetTextureMapperResMaterial();
        if(!privateMat.ptr()) {clear();return false;}
        auto mapper=privateMat.GetTextureMappers(0);
        if(!mapper.ptr() || u32(mapper.ptr())==u32(src)+0x6cc ||
           mapper.ref().m_CommandCache[7]!=read(0x6f8)) {clear();return false;}
        mapper.ref().m_CommandCache[7]=physical>>3;
        privateMat.SetTextureMappersHash(privateMat.GetTextureMappersHash()^0x1CE5A11u);
        model->setSkeletalAnim(res,"wait");
        auto* a=model->skeletalAnim(0);
        a->setFrameStep(1.f);
        a->setPlayPolicy(PlayPolicy::Loop);
        a->setFrame(0.f);
        return true;
    }
    void present(const ice::Box& bud,float z) {
        Mtx34 transform;
        transform.identity();
        transform.setTranslation(bud.x,bud.y,z+2);
        model->setDrawMatrix(&transform);
        model->setScale(Vec3f(1,1,1));
        if(!isPaused) model->updateAnimation();
        model->update();
        Renderer::instance()->drawModel(model->getGfxWrapper());
    }
    void clear() {
        if(model) {model->cleanup();delete model;model=nullptr;}
        if(view) {delete[] view;view=nullptr;}
    }
};
}
