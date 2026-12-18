// Run the actual campaign journal against a strict non-sparse file.
// Device-independent. No game, SDK or emulator required.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
using u8=std::uint8_t;
using u16=std::uint16_t;
using u32=std::uint32_t;
#include "SaveFormat.hpp"
static void copyBytes(void* dst,const void* src,unsigned len){std::memcpy(dst,src,len);}
static void trace(const char*,u32=0,u32=0,u32=0,u32=0){}
namespace device {
    static std::vector<u8> bytes;
    static unsigned reads,writes,grows,closes,opens;
    static bool missing,denied,corrupt,noSpace,noRead;
    static int cut=-1;
}
using namespace device;
static u32 sdOpen(u32* h,u32 mode){
    if(denied||(missing&&!(mode&4)))return 1;
    missing=false;*h=42;opens++;return 0;
}
static void sdClose(u32 h){assert(h==42);closes++;}
static u32 sdSize(u32 h,u32& n){assert(h==42);n=bytes.size();return 0;}
static u32 sdExtend(u32 h,u32 n){
    assert(h==42&&n>bytes.size());grows++;
    if(noSpace)return 1;
    bytes.resize(n);return 0;
}
static u32 sdRead(u32 h,u32 off,void* dst,u32 count,u32& n){
    assert(h==42&&count&&off+count<=bytes.size());
    if(noRead)return 1;
    reads++;
    copyBytes(dst,bytes.data()+off,count);
    n=count;return 0;
}
static u32 sdWrite(u32 h,u32 off,const void* src,u32 count,u32& n){
    assert(h==42&&off+count<=bytes.size());writes++;
    n=cut<0?count:u32(cut);
    copyBytes(bytes.data()+off,src,n);
    if(corrupt)bytes.at(off+12)^=1;
    return 0;
}
#include "JournalIO.hpp"

static void boot(){
    assert(opens==closes);
    opens=closes=reads=writes=grows=0;
    loaded=readonly=sdError=false;
    journal={};temp={};knownLength=0;
    openJournal();
    assert(opens==closes);
}
static void clearDisk(unsigned length=0){
    bytes.assign(length,0);
    missing=denied=corrupt=noSpace=noRead=false;
    cut=-1;
}
static void firstRun(){
    for(int start:{-1,0,5480,10960}){
        clearDisk(start<0?0:start);
        missing=start<0;boot();
        assert(!missing&&!sdError&&loaded&&!readonly&&!journal.seq&&!writes);
        if(start<=0)assert(!reads);
        journal.noItems=1;
        assert(commit()&&bytes.size()==saveBytes&&journal.seq==1&&writes==1);
        assert((start<int(saveBytes))==(grows==1));
        auto& m=journal.slots[0];
        m.active=m.world=m.node=1;
        m.flags[0][1]=29;
        m.coins=57;m.lives=5;
        assert(commit()&&journal.seq==2);
        boot();
        assert(journal.noItems==1&&journal.seq==2&&m.flags[0][1]==29&&m.coins==57&&m.lives==5);
        assert(commit()&&journal.seq==3&&!grows);
    }
}
static void errors(){
    clearDisk();denied=true;boot();
    assert(!loaded&&sdError&&!commit()&&!writes);
    denied=false;openJournal();assert(loaded&&!sdError);
    noSpace=true;assert(!commit()&&sdError&&bytes.empty()&&!journal.seq);
    noSpace=false;assert(commit()&&journal.seq==1);
    missing=true;assert(!commit()&&journal.seq==1);
    missing=false;
    const auto ok=bytes;
    noRead=true;boot();
    assert(!loaded&&readonly&&!commit()&&bytes==ok);
    noRead=false;
    openJournal();assert(loaded&&!readonly);
    corrupt=true;
    assert(!commit()&&journal.seq==1&&sdError);
    corrupt=false;boot();assert(loaded&&journal.seq==1);
    for(u32 sz:{1u,3184u,5480u,10960u,10961u}){
        clearDisk(sz);
        bytes.back()=0x75;
        auto expected=bytes;
        boot();assert(!loaded&&sdError&&!commit()&&!writes&&!grows&&expected==bytes);
    }
}
static void legacy(){
    for(int bank:{0,1}){
        u32 old[398]={magic,1,98,3};
        ((u8*)old)[16]=5;((u8*)old)[17]=2;((u8*)old)[18]=1;
        old[397]=digest((u8*)old,sizeof(old)-4);
        clearDisk(3184);bytes[0]=0x71;
        copyBytes(bytes.data()+1592*bank,old,sizeof(old));
        auto original=bytes;
        boot();
        assert(loaded&&journal.seq==99&&journal.slots[0].world==5);
        assert(commit()&&journal.seq==100&&bytes.size()==saveBytes);
        assert(!std::memcmp(bytes.data(),original.data(),original.size()));
        boot();assert(loaded&&journal.seq==100&&journal.slots[0].node==2);
        assert(commit()&&journal.seq==101);
    }
}
static void tears(){
    clearDisk();boot();journal.noItems=2;
    assert(commit()&&journal.seq==1);
    auto first=bytes;
    for(int n:{0,1,11,19,47,524,1052,1592,3000,4189,5479}){
        bytes=first;boot();cut=n;journal.noItems=1;
        assert(!commit()&&journal.seq==1);cut=-1;
        boot();
        assert(loaded&&journal.seq==1&&journal.noItems==2);
        bytes.resize(bankBytes+n);
        boot();assert(loaded&&journal.seq==1&&journal.noItems==2);
        assert(commit()&&journal.seq==2);
    }
    Journal last=journal;
    last.seq=~0u;last.crc=checksum(last);
    clearDisk(saveBytes);copyBytes(bytes.data(),&last,bankBytes);
    boot();assert(loaded&&journal.seq==~0u);
    assert(commit()&&journal.seq==2);
    assert(!std::memcmp(bytes.data(),&last,bankBytes));
    boot();assert(loaded&&journal.seq==2);
}
int main(){
    firstRun();errors();legacy();tears();
    assert(opens==closes);
    std::puts("Save I/O passed. First run, recovery, legacy migration, strict EOF, no space, I/O errors and sequence rollover.");
}
