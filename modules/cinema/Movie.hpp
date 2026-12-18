#pragma once
// This header is part of campaign. All disk and GPU work stays on the
// main thread. The audio loader only checks the one atomic flag.
namespace movie {
using namespace scene_stream;
static scene_stream::Directory clips;
static void* file;
static Word *texture,*block;
static unsigned playing,cursor,firstFrame;
static bool failed,departing;
static Reel pending;
static int destination;
static unsigned current(){return __atomic_load_n(&playing,__ATOMIC_RELAXED);}
static bool active(){return current()!=0;}
static int soundtrack(Reel id){
    return id==Rescue?6:id==After?5:id==Staff?4:9;
}
static void resetSeries(){pending=None;destination=0;}
static void close(){
    if(file){
        // Gold uses this nn::fs close wrapper after TryOpenFile at 0x1294c4.
        reinterpret_cast<void(*)(void*)>(0x1400e4)(file);
        file=nullptr;
    }
    __atomic_store_n(&playing,0u,__ATOMIC_RELAXED);
}
static void release(){
    if(texture){
        dynamicgfx::finishDraws();
        SystemHeap->free(texture);
        texture=block=nullptr;
    }
    departing=false;
}
static bool read(unsigned offset,void* dst,unsigned bytes){
    s32 total=0;
    return !bytes||(file&&::TryReadFile(&total,file,offset,dst,bytes).isSuccess()&&unsigned(total)==bytes);
}
static void prepare(Reel id){
    close();
    release();
    failed=false;cursor=firstFrame=0;
    const wchar_t* name=id==Rescue?L"rom:/Demo/Ending.bin":
                        id==After?L"rom:/Demo/Epilogue.bin":L"rom:/Demo/Opening.bin";
    if(!SystemHeap||::TryOpenFile(&file,name,1).isFailure()){
        file=nullptr;
        trace("no movie",id);
        return;
    }
    s64 bytes=0;
    if(::TryGetFileSize(&bytes,file).isFailure()||bytes<=0||bytes>100000000||
       !read(0,&clips,4*sizeof(Word))||!clips.count||clips.count>scene_stream::capacity||
       !read(4*sizeof(Word),clips.offset,(1+clips.count)*sizeof(Word))||!clips.valid(unsigned(bytes))){
        trace("bad movie",id);
        close();return;
    }
    const unsigned capacity=textureBytes+packetBytes;
    texture=static_cast<Word*>(SystemHeap->tryAlloc(capacity,128));
    if(!texture||u32(texture)<0x14000000||u32(texture)>0x1c000000-capacity||
        (u32(texture)&127)||!nngxGetPhysicalAddr(texture)){
        trace("movie memory");
        close();release();return;
    }
    block=texture+textureBytes/sizeof(Word);
    __builtin_memset(texture,0,textureBytes);
    trace("movie start",id,u32(texture),nngxGetPhysicalAddr(texture),unsigned(bytes));
    __atomic_store_n(&playing,unsigned(id),__ATOMIC_RELAXED);
}
static bool apply(){
    if(cursor>=clips.count)return false;
    const unsigned a=clips.offset[cursor],size=clips.offset[cursor+1]-a;
    if(!read(a,block,size))return false;
    dynamicgfx::finishDraws();
    if(!unpack(block,size,texture))return false;
    ++cursor;
    return true;
}
static bool layout(Panes& p){
    if(!active()&&!departing)return false;
    if(auto* b=p.l->getPane("WiyBar")){
        p.move(b,34,174,1+int(cursor*252/clips.count),6);
        return true;
    }
    auto* pane=static_cast<nw::lyt::Picture*>(p.l->getPane("WiyMovie"));
    if(!pane)return false;
    if(failed||departing||!texture)return true;
    auto* mat=pane->material;
    auto* image=mat?static_cast<nw::lyt::TexMap*>(mat->mem):nullptr;
    if(!image||image->width!=512||image->height!=256||image->u32Format!=12){
        trace("bad movie pane",image?image->width:0,image?image->height:0,image?image->u32Format:0);
        failed=true;return true;
    }
    void* physical=reinterpret_cast<void*>(nngxGetPhysicalAddr(texture));
    if(image->physicalAddress!=physical){
        p.begin();
        trace("opening texture",u32(image->physicalAddress),u32(physical));
        image->physicalAddress=physical;
    }
    return true;
}
static bool finished(unsigned time,const Pad& p){
    if(!firstFrame)firstFrame=time;
    const unsigned tick=time-firstFrame;
    if(tick==2&&(current()==Rescue||current()==After))wii_music::ensureMapSong(soundtrack(Reel(current())));
    if(failed||tick>=clips.duration||(tick>12&&((p.hit&(Start|A|B))||p.tap)))return true;
    if(tick/step>=cursor&&!apply()){failed=true;return true;}
    return false;
}
}
