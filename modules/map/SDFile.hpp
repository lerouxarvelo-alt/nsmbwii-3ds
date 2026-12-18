#pragma once
// USA Gold synchronous SD archive adapter. Never open the native save archive.
static u32 sdOpen(u32* f,u32 flags){
    static const char path[]="/NSMB2-WiiSave.dat";
    using Direct=u32(*)(u32*,u32*,u32,u32,u32,const void*,u32,u32,const void*,u32,u32,u32);
    return reinterpret_cast<Direct>(0x11bec8)((u32*)0x5f3118,f,0,9,1,"",1,3,path,sizeof(path),flags,0);
}
static void sdClose(u32 f){
    reinterpret_cast<u32(*)(u32*)>(0x1410c8)(&f);
    nn::Handle h;h.handle=f;svcCloseHandle(h);
}
static u32 sdSize(u32 f,u32& n){
    using Fn=u32(*)(u32*,u64*);
    u64 bytes=0;
    u32 err=reinterpret_cast<Fn>(0x141154)(&f,&bytes);
    if(err)return err;
    if(bytes>0xffffffffu)return ~0u;
    n=u32(bytes);
    return 0;
}
static u32 sdExtend(u32 f,u32 bytes){
    // FSFILE_SetSize. The game has a GetSize wrapper but no matching setter.
    // The caller only extends a recognized file after checking its length.
    volatile u32* tls;
    asm volatile("mrc p15, 0, %0, c13, c0, 3":"=r"(tls)::"memory");
    volatile u32* cmd=tls+0x80/sizeof(u32);
    cmd[0]=0x08050080;
    cmd[1]=bytes;
    cmd[2]=0;
    nn::Handle h;h.handle=f;
    auto result=svcSendSyncRequest(h);
    return result.isFailure()?result.code:cmd[1];
}
static u32 sdRead(u32 f,u32 at,void* dst,u32 bytes,u32& n){
    using Fn=u32(*)(u32*,u32*,u32,u32,void*,u32);
    n=0;
    return reinterpret_cast<Fn>(0x141070)(&f,&n,at,0,dst,bytes);
}
static u32 sdWrite(u32 f,u32 at,const void* src,u32 bytes,u32& n){
    using Fn=u32(*)(u32*,u32*,u32,u32,const void*,u32,u32);
    n=0;
    return reinterpret_cast<Fn>(0x1410f4)(&f,&n,at,0,src,bytes,1);
}
