#pragma once
// The base event planes always exist. This optional map-only page replaces
// selected materials when its header, payload and physical range all agree.
namespace actor_detail {
static constexpr unsigned size=256*256;
template<unsigned magic,wchar_t prefix,unsigned edge=256> struct Sheet {
    static_assert(edge==256||edge==512,"Unexpected actor sheet dimensions");
    static constexpr unsigned size=edge*edge;
    u8* pixels;
    unsigned region;
    void* address;

    void release() {
        if(!pixels)return;
        dynamicgfx::finishDraws();
        SystemHeap->free(pixels);
        pixels=nullptr;address=nullptr;region=0;
    }

    void transfer(unsigned id,void* file) {
        if(pixels)return;
        unsigned head[4]={};
        s64 length=0;
        s32 read=0;
        bool ok=::TryGetFileSize(&length,file).isSuccess()&&length==s64(size+sizeof(head))&&
                ::TryReadFile(&read,file,0,head,sizeof(head)).isSuccess()&&read==sizeof(head)&&
                head[0]==magic&&head[1]==id&&head[2]==size;
        u8* candidate=ok?static_cast<u8*>(SystemHeap->tryAlloc(size,128)):nullptr;
        ok=candidate&&u32(candidate)>=0x14000000&&u32(candidate)<=0x1c000000-size&&
           !(u32(candidate)&127);
        const unsigned physical=ok?nngxGetPhysicalAddr(candidate):0;
        ok=physical&&nngxGetPhysicalAddr(candidate+size-1)==physical+size-1&&
           ::TryReadFile(&read,file,sizeof(head),candidate,size).isSuccess()&&
           read==size&&digest(candidate,size)==head[3];
        if(ok){
            pixels=candidate;
            address=reinterpret_cast<void*>(physical);
            region=id;
        }else if(candidate){
            // A rejected staging buffer has never been assigned to a material.
            SystemHeap->free(candidate);
        }
        trace(prefix==L'B'?"ship page":prefix==L'G'?"entry page":"patrol page",id,ok,physical);
    }

    void load(unsigned id) {
        if(!SystemHeap||pixels||id<1||id>8)return;
        wchar_t path[]=L"rom:/Demo/Actor/W1.bin";
        path[16]=prefix;
        path[17]=wchar_t('0'+id);
        void* file=nullptr;
        if(::TryOpenFile(&file,path,1).isFailure())return;
        transfer(id,file);
        reinterpret_cast<void(*)(void*)>(0x1400e4)(file);
    }

    bool bind(Panes& p,nw::lyt::Pane* pane) {
        if(!pixels||region!=unsigned(world)||!pane)return false;
        auto* material=static_cast<nw::lyt::Picture*>(pane)->material;
        auto* tex=material?static_cast<nw::lyt::TexMap*>(material->mem):nullptr;
        if(!tex||tex->u32Format!=13)return false;
        if(tex->physicalAddress!=address){
            p.begin();
            tex->physicalAddress=address;
            tex->width=tex->realWidth=edge;
            tex->height=tex->realHeight=edge;
            tex->u32WidthHeight=(edge<<16)|edge;
        }
        return true;
    }
};
static Sheet<0x31434154,L'W'> actors;
#if TWIN_GRASSLAND
static Sheet<0x31455447,L'G'> portals;
static Sheet<0x31534641,L'B',512> fleet;
#endif
static void load(unsigned id) {
    actors.load(id);
#if TWIN_GRASSLAND
    if(id==1){portals.load(id);fleet.load(id);}
#endif
}
static void release() {
#if TWIN_GRASSLAND
    fleet.release();
    portals.release();
#endif
    actors.release();
}
static bool bind(Panes& p,nw::lyt::Pane* pane) {return actors.bind(p,pane);}
}
