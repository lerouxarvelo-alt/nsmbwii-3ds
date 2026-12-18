#pragma once
#include "Copy.hpp"
#include "sys/ResourceMgr.h"
#include "nn/gx.h"
extern "C" u32 nngxGetPhysicalAddr(const void*);

// CPU stores to 3DS VRAM fault during gameplay. Give just the two playable
// models their own live linear streams before the native CGFX setup runs.
// Keep the original resource arena and all non-player resources unchanged.
namespace dynamicgfx {
inline bool linear(const void* data,u32 bytes) {
    const u32 start=u32(data);
    return bytes && bytes<=0x08000000u && start>=0x14000000u &&
           start<=0x1c000000u-bytes && !(start&3);
}

struct Layout { u32 length, ref, device, capacity, offset; };
static constexpr Layout parts[]={
    {0x4784,0x4788,0x478c,71040,    0},
    {0x474c,0x4750,0x4764,12960,71040},
    {0x49d4,0x49d8,0x49dc, 1728,84096},
    {0x499c,0x49a0,0x49b4,  168,85888},
    {0x4bb4,0x4bb8,0x4bcc,  354,86144},
    {0x4dcc,0x4dd0,0x4de4,  345,86528},
    {0xd97c,0xd980,0xd98c,10880,86912}
};
constexpr unsigned arenaBytes=97792;
// The modified CGFX advertises the largest suit's capacities. The actual
// native vertex arrays end much earlier. The bytes that follow belong to
// other meshes, so never restore those as vertices (not even for a frame).
constexpr u32 nativeLength[2][7]={
    {30560,5220,864,72,354,345,10880},
    {30760,5172,864,72,348,345,10880}
};
inline void upload(u8* dst,u32 capacity,const void* src,u32 used,u32 stride=0) {
    if(used>capacity)return;
    if(used)copyBytes(dst,src,used);
    if(used==capacity)return;
    // Repeat a real vertex to keep normals and joint IDs valid even for
    // a delayed draw using indices from a larger suit. The first stride
    // is copied once, then the initialized run is doubled each pass.
    if(stride && used>=stride && !(used%stride) && !(capacity%stride)) {
        const u32 gap=capacity-used;
        copyBytes(dst+used,dst,stride);
        for(u32 n=stride;n<gap;n*=2)copyBytes(dst+used+n,dst+used,n<gap-n?n:gap-n);
    } else __builtin_memset(dst+used,0,capacity-used);
}
// Gold submits draws asynchronously. Its own completion routine returns
// immediately if the command queue is idle. Only call this when changing
// a whole mesh or reclaiming resources already submitted to the renderer.
inline void finishDraws() {nngxWaitCmdlistDone();}
struct Backing {
    u8* memory;
    const u8* file;
    const u8* original[7];
    unsigned worn;
    bool matches(const u32* f,bool luigi) const {
        if(!memory || file!=reinterpret_cast<const u8*>(f) || !linear(memory,arenaBytes))return false;
        for(int j=0;j<7;++j) {
            const auto& t=parts[j];
            const u32 cap=j==4 && luigi?348u:t.capacity;
            if(f[t.length/4]!=cap || f[t.device/4]!=0 ||
               u32(file)+t.ref+f[t.ref/4]!=u32(memory)+t.offset)return false;
        }
        return true;
    }
};
static Backing backing[2];
inline void prepare(Resource* resource) {
    auto* mgr=ResourceMgr::instance;
    if(!resource || !mgr || !mgr->resourceList || !SystemHeap)return;
    const u32 rel=u32(resource)-u32(mgr->resourceList);
    if(rel>=256*sizeof(Resource) || rel%sizeof(Resource))return;
    auto* file=resource->binaryData;
    if(!linear(file,16))return;
    auto* f=reinterpret_cast<u32*>(file);
    if(f[0]!=0x58464743 || (f[3]!=317312 && f[3]!=356096) || !linear(file,f[3]))return;
    const bool li=f[3]==356096;
    Backing& b=backing[li];
    if(b.matches(f,li))return;
    // Validate every reference before committing any redirect. Native
    // vertex and eye capacities share padding in the original resource.
    for(int j=0;j<7;++j) {
        const auto& t=parts[j];
        const u32 n=j==4 && li?348u:t.capacity;
        if(f[t.length/4]!=n || f[t.device/4] || !f[t.ref/4] ||
           f[t.ref/4]>f[3]-t.ref-n || (f[t.ref/4]&3))return;
    }
    // SystemHeap lives for the whole program. Allocate at most once per
    // character, including on course changes and returns to the title.
    if(!b.memory) {
        auto* m=static_cast<u8*>(SystemHeap->tryAlloc(arenaBytes,128));
        if(!m)return;
        if(!linear(m,arenaBytes) || (u32(m)&127) || !nngxGetPhysicalAddr(m)) {
            SystemHeap->free(m);
            return;
        }
        b.memory=m;
    }
    else finishDraws();
    b.file=file;
    b.worn=0;
    for(int j=0;j<7;++j) {
        const auto& t=parts[j];
        auto* d=b.memory+t.offset;
        b.original[j]=file+t.ref+f[t.ref/4];
        upload(d,f[t.length/4],b.original[j],nativeLength[li][j],j==0?40:j==2?36:0);
        f[t.ref/4]=u32(d)-(u32(file)+t.ref);
    }
    resource->setVramLocations(NN_GX_MEM_FCRAM,NN_GX_MEM_FCRAM,NN_GX_MEM_FCRAM);
}
} // namespace dynamicgfx
