#pragma once
// High detail layer streamed once on the map load. Keep a small complete
// fallback in the layout, so a missing optional file never blocks progress.
namespace landscape {
struct PageList {
    unsigned magic,version,id,w,h,x,y,count;
    static unsigned edge(unsigned n){
        unsigned p=8;
        while(p<n&&p<1024)p*=2;
        return p;
    }
    // V3 reserves the transparent top band for motion and stores the World 1 silhouette in the ETC1A4 alpha plane. Each
    // texture is still at most 1024 x 512 and the pair fits in one MiB.
    unsigned format()const{return version==3?13u:12u;}
    unsigned pageSize()const{return version==3?x*y:x*y/2;}
    unsigned bytes()const{return count*pageSize();}
    bool valid(unsigned world,unsigned width,unsigned height,s64 size)const{
        unsigned expected=1;
#if TWIN_GRASSLAND
        if(world==1)expected=3;
#endif
        if(magic!=0x474c5754||version!=expected||id!=world||world<1||world>9)return false;
        if(w!=width*2||h!=height*2||!w||!h||w>2048||h>2048||((w|h)&7))return false;
        if(x!=edge(w)||y!=edge(h)||count!=unsigned(1+(x<w)+(y<h))||count>2)return false;
        return bytes()<=1048576&&size==s64(bytes()+sizeof(PageList));
    }
};
static PageList pages;
static u8* pixels;
static void release(){
    if(!pixels)return;
    dynamicgfx::finishDraws();
    SystemHeap->free(pixels);
    pixels=nullptr;
    pages={};
}
static void load(int region,int width,int height){
    release();
    if(!SystemHeap||region<1||region>9)return;
    wchar_t path[]=L"rom:/Demo/Map/W1.bin";
    path[15]=wchar_t('0'+region);
    void* f=nullptr;
    if(::TryOpenFile(&f,path,1).isFailure()){trace("map missing",region);return;}
    s64 size=0;
    s32 used=0;
    bool ok=::TryGetFileSize(&size,f).isSuccess()&&size>32&&
        ::TryReadFile(&used,f,0,&pages,sizeof(pages)).isSuccess()&&used==sizeof(pages)
        &&pages.valid(region,width,height,size);
    if(ok){
        unsigned n=pages.bytes();
        pixels=static_cast<u8*>(SystemHeap->tryAlloc(n,128));
        ok=pixels&&u32(pixels)>=0x14000000&&u32(pixels)<=0x1c000000-n&&!(u32(pixels)&127)
           &&nngxGetPhysicalAddr(pixels)&&nngxGetPhysicalAddr(pixels+n-1)==nngxGetPhysicalAddr(pixels)+n-1;
        if(ok)ok=::TryReadFile(&used,f,sizeof(pages),pixels,n).isSuccess()&&unsigned(used)==n;
    }
    reinterpret_cast<void(*)(void*)>(0x1400e4)(f);
    trace("map pages",region,ok,u32(pixels),pages.bytes());
    if(!ok)release();
}
static bool show(Panes& p,int region,int vx,int vy){
    if(!pixels||pages.id!=unsigned(region))return false;
    for(unsigned j=0;j<pages.count;++j){
        auto* b=p.numbered("WiyLocal",j);
        auto* mat=b?static_cast<nw::lyt::Picture*>(b)->material:nullptr;
        auto* img=mat?static_cast<nw::lyt::TexMap*>(mat->mem):nullptr;
        if(!img||img->u32Format!=pages.format())return false;
        void* address=reinterpret_cast<void*>(nngxGetPhysicalAddr(pixels+j*pages.pageSize()));
        if(img->physicalAddress!=address){
            p.begin();
            trace("install page",j,img->u32WidthHeight,img->u32Format,u32(address));
            img->physicalAddress=address;
            img->width=img->realWidth=pages.x;
            img->height=img->realHeight=pages.y;
            img->u32WidthHeight=(pages.x<<16)|pages.y;
        }
        int x=j&&pages.w>pages.x?int(pages.x):0;
        int y=j&&pages.h>pages.y?int(pages.y):0;
        int w=int(pages.w)-x,h=int(pages.h)-y;
        if(unsigned(w)>pages.x)w=pages.x;
        if(unsigned(h)>pages.y)h=pages.y;
        // Leave two rows between the poses and the filtered island edge.
        int top=pages.version==3?86:0;
        p.blit(b,x/2-vx,(y+top)/2-vy,0,top,w,h-top,w/2,(h-top)/2,pages.x,pages.y);
    }
    return true;
}
}
