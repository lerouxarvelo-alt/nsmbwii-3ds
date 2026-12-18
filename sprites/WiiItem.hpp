#pragma once
// Item models use Gold's standard material and allocator. Keep FCRAM
// resources alive through the fence and dispose of models before room exit.
namespace campaign_item {
template<bool rigid> struct ModelInstance {
    alignas(HeapAllocator) u8 storage[sizeof(HeapAllocator)];
    Model* object;
    u8* src;

    static void load(ResourceMgr* mgr,const char* key,const char* path) {
        if(!mgr || mgr->getResource(key))return;
        mgr->loadFile2(path,NN_GX_MEM_FCRAM,NN_GX_MEM_FCRAM,NN_GX_MEM_FCRAM,
                       false,*reinterpret_cast<const sead::SafeString*>(0x006032f0));
    }
    static void release(ResourceMgr* mgr,const char* key) {
        if(!mgr || !key || !*key || !mgr->getResource(key))return;
        // USA Gold's unloadFile (0x23d548) searches after the final
        // slash. A bare key selects the empty string and leaks the model.
        // ResourceMgr stores at most 31 characters plus the terminator.
        char path[5+32]="Item/";
        unsigned i=0;
        for(;i<31 && key[i];++i)path[i+5]=key[i];
        if(!key[i])mgr->unloadFile(path);
    }
    bool valid(unsigned bytes,unsigned count)const {
        if(!dynamicgfx::linear(src,bytes))return false;
        auto* f=reinterpret_cast<const u32*>(src);
        unsigned offset=0x9e4+f[0x9e4/4];
        return f[0]==0x58464743 && f[3]==bytes && f[0x9a0/4]==0x1403 &&
               f[0x9e0/4]==count*36 && f[0x9e8/4]==0 &&
               offset>=0x4b80 && offset<=bytes-count*36;
    }
    bool prepare(const char* key,unsigned bytes,unsigned count) {
        if(object)return valid(bytes,count);
        if(!ActorHeap || !ResourceMgr::instance)return false;
        auto* res=ResourceMgr::instance->getResource(key);
        if(!res || !res->binaryData)return false;
        src=res->binaryData;
        if(!valid(bytes,count)){src=nullptr;return false;}
        auto* buf=static_cast<u8*>(::operator new(rigid?sizeof(Model):64,ActorHeap,4));
        if(!buf)return false;
        auto* alloc=new(storage) HeapAllocator();
        alloc->link(ActorHeap);
        auto m=nw::gfx::res::ResModel(src+0x180);
        if(rigid) {
            // Gold's static model path never binds an item animation. In
            // particular the unit disk and its collision keep the same pivot,
            // scale and depth throughout a revolution. Gold passes its
            // HeapAllocator directly to the SDK model constructor.
            object=new(buf) Model();
            object->create(&m,reinterpret_cast<nw::os::IAllocator*>(alloc),
                           nw::gfx::Model::BufferOption(0x834));
        } else {
            auto a=nw::anim::res::ResAnim(src+0x3428);
            using Construct=AnimModelBase*(*)(void*,int,void*,int,void*,int,void*);
            auto* animated=reinterpret_cast<Construct>(0x28a880)(buf,1,buf+56,1,buf+60,0,buf+64);
            animated->setup(&m,&a,alloc,res,res,nw::gfx::Model::BufferOption(0x834));
            object=animated;
        }
        return true;
    }
    void submit(Mtx34& matrix,float scale=1.f) {
        object->setDrawMatrix(&matrix);
        object->setScale(Vec3f(scale,scale,scale));
        object->update();
        Renderer::instance()->drawModel(object->getGfxWrapper());
    }
    void clear() {
        if(object){object->cleanup();delete object;object=nullptr;}
        src=nullptr;
    }
};

using ItemModel=ModelInstance<false>;
using RigidModel=ModelInstance<true>;
} // namespace campaign_item
