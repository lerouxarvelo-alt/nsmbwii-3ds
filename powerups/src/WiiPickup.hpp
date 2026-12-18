#pragma once
#include "WiiItems.hpp"
#include "DynamicGfx.hpp"
#include "IceBloom.hpp"

namespace prize {
inline bool start() {
    auto* s=StageInfo::instance();
    return s && !s->mode && !s->world && !s->level && !s->area &&
           s->entranceType!=StageInfo::EntranceType::FROM_CHECKPOINT;
}
struct Item;
// Both displays share one pickup resource. Queue only the permanent
// Item owner. clear() invalidates the request before a room unload.
static Item* spinning;
static unsigned phase;
struct Item {
    alignas(HeapAllocator) u8 storage[sizeof(HeapAllocator)];
    AnimModelBase* model;
    u8* src;
    ice::Box box;
    bool active;
    static const char* key(int i) {return i?"FrostPropeller":"FrostPenguin";}
    static const char* path(int i) {return i?"Item/FrostPropeller":"Item/FrostPenguin";}
    static void fetch(ResourceMgr* r,int i) {
        if(r && StageInfo::instance() && !StageInfo::instance()->mode && !r->getResource(key(i)))
            r->loadFile2(path(i),
                NN_GX_MEM_FCRAM,NN_GX_MEM_FCRAM,NN_GX_MEM_FCRAM,false,*reinterpret_cast<const sead::SafeString*>(0x006032f0));
    }
    static void unload(ResourceMgr* r,int i) {
        // Gold needs the path for release and the basename for lookup.
        if(r && r->getResource(key(i)))r->unloadFile(path(i));
    }
    bool make(int i) {
        if(model)return true;
        if(!ActorHeap || !ResourceMgr::instance)return false;
        auto* res=ResourceMgr::instance->getResource(key(i));
        if(!res || !res->binaryData)return false;
        src=res->binaryData;
        auto* f=reinterpret_cast<const u32*>(src);
        if(f[0]!=0x58464743 || f[3]!=(i?44288u:48384u) ||
           f[0x9e0/4]!=(i?17172u:20808u) || f[0x9a0/4]!=0x1403)return false;
        auto* alloc=new(storage) HeapAllocator();
        alloc->link(ActorHeap);
        auto m=nw::gfx::res::ResModel(src+0x180);
        auto a=nw::anim::res::ResAnim(src+0x3428);
        auto* buf=static_cast<u8*>(::operator new(64,ActorHeap,4));
        if(!buf)return false;
        using Construct=AnimModelBase*(*)(void*,int,void*,int,void*,int,void*);
        model=reinterpret_cast<Construct>(0x28a880)(buf,1,buf+56,1,buf+60,0,buf+64);
        model->setup(&m,&a,alloc,res,res,nw::gfx::Model::BufferOption(0x834));
        return true;
    }
    void present(int i,unsigned tick,float z) {
        if(!model || !active)return;
        unsigned f=i?tick%60:tick%84;
        auto* m=i?fly[f].m:waddle[f].m;
        if(i) {spinning=this;phase=f;}
        Mtx34 transform;
        for(int j=0;j<3;++j)for(int k=0;k<4;++k)transform.rows[j][k]=m[j*4+k];
        transform.rows[0][3]+=box.x;
        transform.rows[1][3]+=box.y+(i?2.4f:1.f);
        transform.rows[2][3]+=z+2;
        model->setDrawMatrix(&transform);
        model->setScale(Vec3f(.9f,.9f,.9f));
        model->update();
        Renderer::instance()->drawModel(model->getGfxWrapper());
    }
    void commitRotor(unsigned f) {
        if(dynamicgfx::linear(src,44288)) {
            auto* b=reinterpret_cast<const u32*>(src);
            // Native FCRAM setup keeps the device address null and uses
            // the file-relative stream. With any other layout, draw the
            // unmodified pickup instead of touching the GPU allocation.
            if(b[0x9e8/4]==0 && b[0x9e4/4]==0x5980-0x9e4 &&
               b[0x9e0/4]==477*36 && b[3]==44288) {
                auto* v=reinterpret_cast<float*>(src+0x5980)+335*9;
                const float* r=blade[f].m;
                for(unsigned k=0;k<142;++k) {
                    const float* orig=bladeRest[k];
                    for(int j=0;j<3;++j) {
                        const auto* row=r+4*j;
                        v[k*9+j]=row[0]*orig[0]+row[1]*orig[1]+row[2]*orig[2]+row[3];
                        v[k*9+j+3]=row[0]*orig[3]+row[1]*orig[4]+row[2]*orig[5];
                    }
                }
            }
        }
    }
    void clear() {
        if(spinning==this)spinning=nullptr;
        if(model) {model->cleanup();delete model;model=nullptr;}
        active=false;src=nullptr;
    }
};
}
