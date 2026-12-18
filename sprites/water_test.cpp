// Host-only test of Wii 1-4 material lookup and the independent wave edge.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>

using u32 = std::uint32_t;
#define mw_bl(address)
enum {NN_GX_MEM_FCRAM=0};
namespace campaign {
static unsigned level;
static unsigned levelKey() {return level;}
}
namespace sead {
struct Heap {};
struct SafeString {
    const char* s;
    SafeString(const char* value):s(value) {}
    bool isEqual(const char* other) const {return std::strcmp(s,other)==0;}
};
}
struct Resource {
    const void* binaryData = nullptr;
    const char* path = nullptr;
    bool loadArchive(const sead::SafeString& p,sead::Heap* h,int align) {
        assert(!h && align==128);
        path = p.s;
        return true;
    }
};
struct ResourceMgr {
    Resource half,full,stock;
    unsigned retired=0;
    Resource* getResource(const sead::SafeString& key) {
        return key.isEqual("WiiReefHalf")?&half:key.isEqual("WiiReefFull")?&full:&stock;
    }
    void loadFile2(const char*,int,int,int,bool,const sead::SafeString&) {assert(false);}
    void unloadFile(const sead::SafeString& p) {
        assert(p.isEqual("Map_obj/WiiReefHalf") || p.isEqual("Map_obj/WiiReefFull"));
        retired += p.isEqual("Map_obj/WiiReefHalf")?1:2;
    }
};
#include "WiiWaterArtGame.hpp"

int main(int argc,char** argv) {
    using namespace wii_water;
    assert(argc==3);
    u32 headers[2][4];
    for(int i=0;i<2;++i) {
        FILE* f=std::fopen(argv[i+1],"rb");
        assert(f);
        assert(std::fread(headers[i],4,4,f)==4);
        std::fseek(f,0,SEEK_END);
        assert(std::ftell(f)==long(assets[i].bytes));
        std::fclose(f);
    }
    ResourceMgr mgr;
    mgr.half.binaryData=headers[0]; mgr.full.binaryData=headers[1];
    const char* stock="Model/Map_obj/obj_waterhalf.bcres";
    const char* custom="Model/Map_obj/WiiReefHalf.bcres";
    for(unsigned key:{0u,0x101u,0x401u,0x404u,0x104u}) {
        campaign::level=key;
        const bool active=key==0x104;
        assert(loaded==0 && surface(&mgr,"obj_waterhalf")==&mgr.stock);
        Resource top;
        assert(edge(&top,stock,nullptr,128) && top.path==stock);
        fetch(&mgr);
        assert(loaded==(active?3u:0u));
        assert(surface(&mgr,"obj_waterhalf")== (active?&mgr.half:&mgr.stock));
        assert(submerged(&mgr,"obj_waterfull")== (active?&mgr.full:&mgr.stock));
        assert(edge(&top,stock,nullptr,128));
        assert(std::strcmp(top.path,active?custom:stock)==0);
        assert(edge(&top,"other",nullptr,128) && std::strcmp(top.path,"other")==0);
        headers[0][3]++;
        assert(surface(&mgr,"obj_waterhalf")==&mgr.stock);
        headers[0][3]--;
        campaign::level=0;
        assert(edge(&top,stock,nullptr,128) && top.path==stock);
        assert(submerged(&mgr,"obj_waterfull")==&mgr.stock);
        unload(&mgr);
        unload(&mgr);
        assert(mgr.retired==(active?3u:0u) && !loaded);
    }
    std::puts("Verified both model headers, isolated edge and plane hooks, and one-time release.");
}
