// Isolate the streamed actor page from SDK storage and hardware handles.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <vector>
#include <fstream>
#include <iterator>
using u8=unsigned char;
using s32=int32_t;
using s64=int64_t;
using Bytes=std::vector<u8>;

static unsigned digest(const u8* p,unsigned n) {
    unsigned v=~0u;
    while(n--){
        v^=*p++;
        for(int i=0;i<8;++i)v=(v>>1)^((v&1)?0xedb88320u:0);
    }
    return ~v;
}
static int world;
static void trace(const char*,unsigned,bool,unsigned){}
static int finished;
namespace dynamicgfx {static void finishDraws(){++finished;}}
struct Status {bool ok;bool isSuccess(){return ok;}bool isFailure(){return !ok;}};
static unsigned attempts;
static bool shortRead;
static Status TryOpenFile(void**,const wchar_t* path,unsigned){
    assert(!std::wcscmp(path,L"rom:/Demo/Actor/W1.bin"));++attempts;return {false};
}
static Status TryGetFileSize(s64* length,void* file){
    *length=static_cast<Bytes*>(file)->size();return {true};
}
static Status TryReadFile(s32* count,void* handle,unsigned offset,void* dst,unsigned size){
    auto& file=*static_cast<Bytes*>(handle);
    assert(offset+size<=file.size());
    if(shortRead&&offset)size--;
    std::memcpy(dst,file.data()+offset,size);*count=int(size);return {true};
}

struct Heap {
    alignas(128) u8 block[65536];
    bool refuse=false,busy=false,broken=false;
    unsigned count=0;
    void* tryAlloc(unsigned n,unsigned alignment){
        assert(n==sizeof block&&alignment==128&&!busy);
        if(refuse)return nullptr;
        ++count;busy=true;return block;
    }
    void free(void* addr){assert(busy&&addr==block);busy=false;}
};
static Heap heap;
static Heap* SystemHeap=&heap;
static unsigned nngxGetPhysicalAddr(u8* p){
    assert(p>=heap.block&&p<heap.block+sizeof heap.block);
    return 0x20000000u+unsigned(p-heap.block)+(heap.broken&&p!=heap.block?128u:0u);
}
namespace nw {namespace lyt {
struct TexMap {
    unsigned u32Format=13,width=128,height=128,realWidth=128,realHeight=128,u32WidthHeight=0;
    void* physicalAddress=nullptr;
};
struct Material { void* mem=nullptr; };
struct Pane {Material* material=nullptr;};
using Picture=Pane;
}}
struct Panes {int begins=0;void begin(){++begins;}};

// The native target uses a 32-bit virtual address. Project the host block
// onto that address space without truncating a host pointer.
static unsigned virtualBase=0x15000000;
#define u32(ptr) (virtualBase+unsigned((ptr)-heap.block))
#include "ActorDetail.hpp"
#undef u32

int main(int argc,char** argv){
    assert(argc==9);
    using namespace actor_detail;
    auto& pixels=actors.pixels;
    auto& address=actors.address;
    auto& region=actors.region;
    load(0);load(9);assert(!attempts);
    load(1);assert(attempts==1&&!pixels&&!heap.busy);
    for(world=1;world<=8;world++){
        std::ifstream stream(argv[world],std::ios::binary);
        Bytes disk((std::istreambuf_iterator<char>(stream)),{});
        assert(disk.size()==size+16);
        auto reject=[&](Bytes& b){
            actors.transfer(world,&b);
            assert(!pixels&&!address&&!region&&!heap.busy);
        };
        for(int pos:{0,4,8,12,1007,65551}){
            disk[pos]^=8;reject(disk);disk[pos]^=8;
        }
        auto cut=disk;cut.pop_back();reject(cut);
        shortRead=true;reject(disk);shortRead=false;
        heap.refuse=true;reject(disk);heap.refuse=false;
        heap.broken=true;reject(disk);heap.broken=false;
        for(auto a:{0x15000001u,0x13fff000u,0x1c000000u}){virtualBase=a;reject(disk);}
        virtualBase=0x15000000;
        actors.transfer(world,&disk);
        assert(pixels==heap.block&&region==unsigned(world)&&address&&heap.busy);
        assert(!std::memcmp(pixels,disk.data()+16,size));
        Panes s;
        nw::lyt::TexMap img;
        nw::lyt::Material m{&img};
        nw::lyt::Pane pane{&m};
        assert(!actor_detail::bind(s,nullptr));
        img.u32Format=12;
        assert(!actor_detail::bind(s,&pane));
        img.u32Format=13;
        assert(actor_detail::bind(s,&pane));
        assert(actor_detail::bind(s,&pane)&&s.begins==1);
        assert(img.width==256&&img.height==256&&img.physicalAddress==address);
        release();release();
        assert(!actor_detail::bind(s,&pane)&&!heap.busy&&finished==world);
    }
    std::puts("8 actor pages, 104 rejected transfers, 8 releases and missing-file fallback passed");
}
