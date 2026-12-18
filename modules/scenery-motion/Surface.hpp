#pragma once
#include "SurfaceCore.hpp"
namespace ripples {
static Meta sheet;
static Light* cells;
static u16* pixels;
static Window window;
static constexpr unsigned bytes=256*128*2;
static void freeze(){
    // Only the CPU reads this allocation. The texture remains live until
    // the next title/map transition, including during the fade to a course.
    if(cells)SystemHeap->free(cells);
    cells=nullptr;
}
static void release(){
    freeze();
    if(pixels){
        dynamicgfx::finishDraws();
        SystemHeap->free(pixels);
    }
    pixels=nullptr;
    window.reset();sheet={};
}
static void load(int world,int width,int height){
    release();
    if(!SystemHeap||world<1||world>9)return;
    wchar_t path[]=L"rom:/Demo/Tide/R1.bin";
    path[16]=wchar_t('0'+world);
    void* f=nullptr;
    if(::TryOpenFile(&f,path,1).isFailure())return;
    s64 size=0;s32 n=0;
    bool ok=::TryGetFileSize(&size,f).isSuccess()&&size>=32&&size<=524320&&
        ::TryReadFile(&n,f,0,&sheet,sizeof(sheet)).isSuccess()&&n==sizeof(sheet)&&
        sheet.check(world,width,height,unsigned(size));
    if(ok){
        cells=static_cast<Light*>(SystemHeap->tryAlloc(unsigned(size)-sizeof(sheet),128));
        ok=cells&&::TryReadFile(&n,f,sizeof(sheet),cells,unsigned(size)-sizeof(sheet)).isSuccess()&&n==size-sizeof(sheet);
    }
    reinterpret_cast<void(*)(void*)>(0x1400e4)(f);
    if(ok){
        pixels=static_cast<u16*>(SystemHeap->tryAlloc(bytes,128));
        ok=pixels&&u32(pixels)>=0x14000000&&u32(pixels)<=0x1c000000-bytes&&!(u32(pixels)&127)&&
           nngxGetPhysicalAddr(pixels)&&nngxGetPhysicalAddr(pixels+bytes/2-1)==nngxGetPhysicalAddr(pixels)+bytes-2;
    }
    trace("map light",world,ok,sheet.width,sheet.height);
    if(!ok)release();
}
static void paint(Panes& p,int world,int vx,int vy,unsigned frame){
    auto* b=p.l->getPane("WiyLight");
    if(!pixels||!b||sheet.region!=unsigned(world)){p.show(b,false);return;}
    auto* mat=static_cast<nw::lyt::Picture*>(b)->material;
    auto* tex=mat?static_cast<nw::lyt::TexMap*>(mat->mem):nullptr;
    if(!tex||tex->u32Format!=4){p.show(b,false);return;}
    int x=vx,y=vy;
#if TWIN_CAMERA
    x=int(framing::lens.x);y=int(framing::lens.y);
#endif
    if(cells&&window.dirty(x,y,frame)){
        p.begin();
        window.cast(pixels,cells,sheet,x,y,frame);
    }
    if(!window.ready){p.show(b,false);return;}
    auto* address=reinterpret_cast<void*>(nngxGetPhysicalAddr(pixels));
    if(tex->physicalAddress!=address){
        p.begin();
        trace("map shimmer",sheet.region,tex->u32Format,u32(address));
        tex->physicalAddress=address;
        tex->width=tex->realWidth=256;
        tex->height=tex->realHeight=128;
        tex->u32WidthHeight=(256<<16)|128;
    }
    p.blit(b,window.left-vx,window.top-vy,0,0,256,128,512,256,256,128);
}
}
