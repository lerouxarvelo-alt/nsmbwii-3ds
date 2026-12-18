#pragma once

// Gold's liquid renderer keeps ownership of the visible plane, wave state,
// layer order and collision. Only change its material resource in Wii 1-4.
namespace wii_water {
struct Entry {
    const char* key;
    const char* path;
    unsigned bytes;
};
static constexpr Entry assets[]={
    {"WiiReefHalf","Map_obj/WiiReefHalf",45312},
    {"WiiReefFull","Map_obj/WiiReefFull",7808},
};
static unsigned loaded;
static bool applicable() {return campaign::levelKey()==0x104;}
static void fetch(ResourceMgr* mgr) {
    if(!mgr || !applicable())return;
    for(unsigned i=0;i<2;++i) {
        const auto& a=assets[i];
        if(!mgr->getResource(a.key))
            mgr->loadFile2(a.path,NN_GX_MEM_FCRAM,NN_GX_MEM_FCRAM,NN_GX_MEM_FCRAM,
                           false,*reinterpret_cast<const sead::SafeString*>(0x006032f0));
        if(mgr->getResource(a.key))loaded|=1u<<i;
    }
}
static void unload(ResourceMgr* mgr) {
    if(mgr)for(unsigned i=0;i<2;++i) {
        const auto& a=assets[i];
        if((loaded&(1u<<i)) && mgr->getResource(a.key))mgr->unloadFile(a.path);
    }
    loaded=0;
}
static Resource* choose(ResourceMgr* mgr,const sead::SafeString& key,unsigned i) {
    if((loaded&(1u<<i)) && applicable()) {
        auto* replacement=mgr->getResource(assets[i].key);
        if(replacement && replacement->binaryData) {
            const auto* head=reinterpret_cast<const u32*>(replacement->binaryData);
            if(head[0]==0x58464743 && head[3]==assets[i].bytes)return replacement;
        }
    }
    return mgr->getResource(key);
}
mw_bl(0x00252804)
Resource* surface(ResourceMgr* mgr,const sead::SafeString& key) {
    return choose(mgr,key,0);
}
mw_bl(0x002528B8)
Resource* submerged(ResourceMgr* mgr,const sead::SafeString& key) {
    return choose(mgr,key,1);
}
// LiquidTop owns its own local resource, separate from the plane under
// the water. Its destructor and ripple pool stay on the retail path.
mw_bl(0x00455978)
bool edge(Resource* file,const sead::SafeString& path,sead::Heap* heap,int align) {
    if((loaded&1u) && applicable() && path.isEqual("Model/Map_obj/obj_waterhalf.bcres"))
        return file->loadArchive("Model/Map_obj/WiiReefHalf.bcres",heap,align);
    return file->loadArchive(path,heap,align);
}
} // namespace wii_water
