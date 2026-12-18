#pragma once
namespace walker {
static unsigned key,landed;
struct PoseCell {
    unsigned short u,v;
    signed char dx,dy;
    unsigned char w,h;
    bool valid()const{
        return u&&v&&w&&h&&!(w&1)&&!(h&1)&&w<=96&&h<=96&&u+w<512&&v+h<504;
    }
};
static_assert(sizeof(PoseCell)==8,"Unexpected map frame alignment");
static constexpr unsigned packed=256;
static const PoseCell* cells(const u8* page){
    // The unused last complete tile row contains placement data, not texels.
    return reinterpret_cast<const PoseCell*>(page+512*504*2);
}
static bool valid(const u8* page){
    for(unsigned i=0;i<68;++i)if(!cells(page)[i].valid())return false;
    return true;
}
static constexpr unsigned poseIndex(unsigned frame,unsigned idle,int form,int direction,
                                    bool walk,bool jump,bool falling,int height){
    unsigned base=20+16*unsigned(direction);
    if(jump)return base+12+(falling?(height>9?2:3):(height>9?1:0));
    if(walk)return base+(form==4?frame/3:frame/2)%12;
    return (idle/8)%20;
}
static u8* data;
static constexpr unsigned bytes=512*512*2;
static void release(){
    if(data){dynamicgfx::finishDraws();SystemHeap->free(data);}
    key=0;data=nullptr;
}
static bool load(int form,bool luigi){
    if(unsigned(form)>=6||!SystemHeap)return false;
    unsigned fileId=1+form+unsigned(luigi)*6;
    if(fileId==(key&255))return data;
    release();
    key=fileId;landed=mapFrames;
    wchar_t path[]=L"rom:/Demo/Avatar/M0.bin";
    path[17]=luigi?'L':'M';path[18]='0'+form;
    void* file=nullptr;
    if(::TryOpenFile(&file,path,1).isFailure())return false;
    s64 n=0;s32 got=0;
    unsigned head[4]={};
    bool ok=::TryGetFileSize(&n,file).isSuccess()&&n==bytes+sizeof(head)&&
        ::TryReadFile(&got,file,0,head,sizeof(head)).isSuccess()&&got==sizeof(head)&&
        (head[0]==0x31525641||head[0]==0x32525641)&&head[1]==unsigned(luigi)&&head[2]==unsigned(form)&&head[3]==bytes;
    if(ok){
        data=static_cast<u8*>(SystemHeap->tryAlloc(bytes,128));
        ok=data&&u32(data)>=0x14000000&&u32(data)<=0x1c000000-bytes&&!(u32(data)&127)&&
           nngxGetPhysicalAddr(data)&&nngxGetPhysicalAddr(data+bytes-1)==nngxGetPhysicalAddr(data)+bytes-1&&
           ::TryReadFile(&got,file,sizeof(head),data,bytes).isSuccess()&&got==bytes;
    }
    reinterpret_cast<void(*)(void*)>(0x1400e4)(file);
    if(ok&&head[0]==0x32525641){
        ok=valid(data);
        key|=packed;
    }
    trace("map suit",fileId,ok,u32(data));
    if(!ok){release();key=fileId;}
    return ok;
}
static bool pose(Panes& p,int x,int y,int height,int form,bool mini,int direction,bool walk,bool jump,bool falling,bool left){
    auto* ps=players();
    bool luigi=ps&&ps->players[0].playerID==1;
    if(!load(form,luigi))return false;
    auto* pane=p.l->getPane("WiyPlayer");
    auto* mat=pane?static_cast<nw::lyt::Picture*>(pane)->material:nullptr;
    auto* img=mat?static_cast<nw::lyt::TexMap*>(mat->mem):nullptr;
    if(!img)return false;
    auto* dest=reinterpret_cast<void*>(nngxGetPhysicalAddr(data));
    if(img->physicalAddress!=dest){
        p.begin();
        trace("map actor",img->u32Format,u32(dest),img->u32WidthHeight);
        img->physicalAddress=dest;
        img->width=img->realWidth=512;
        img->height=img->realHeight=512;
        img->u32WidthHeight=(512<<16)|512;
    }
    if(key&packed){
        if(unsigned(direction)>=3)return false;
        if(walk||jump||landed>mapFrames)landed=mapFrames;
        const auto index=poseIndex(mapFrames,mapFrames-landed,form,direction,walk,jump,falling,height);
        const PoseCell& f=cells(data)[index];
        int dx=left?-f.dx-f.w/2:f.dx,dy=f.dy,w=f.w/2,h=f.h/2;
        if(mini){dx/=2;dy/=2;w=(w+1)/2;h=(h+1)/2;}
        p.show("WiyMario",false);
        p.blit(pane,x+dx,y-height+dy,left?f.u+f.w:f.u,f.v,left?-f.w:f.w,f.h,w,h,512,512);
        return true;
    }
    // An older sheet still works when the optional visual update is absent.
    unsigned stride=form==4?4:3;
    unsigned step=jump?10+unsigned(falling):walk?2+((mapFrames/stride)&7):(mapFrames/(form==5?6:43))&1;
    unsigned frame=12*direction+step;
    int u=6+84*(frame%6),v=6+84*(frame/6);
    // Feet at (40,72). Keep shadows separate for raised roads.
    int size=mini?18:form==0?36:34;
    int feet=(9*size+5)/10;
    p.show("WiyMario",false);
    p.blit(pane,x-size/2,y-height-feet,left?u+80:u,v,left?-80:80,80,size,size,512,512);
    return true;
}
}
