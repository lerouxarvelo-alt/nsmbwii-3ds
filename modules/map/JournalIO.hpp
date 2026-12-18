#pragma once
// This logic is shared with the strict file simulator in tests/Journal.cpp.
static Journal journal,temp;
static bool loaded,readonly,sdError;
static u32 knownLength;
static constexpr u32 bankBytes=sizeof(Journal),saveBytes=2*bankBytes;

static bool readBanks(u32 f){
    u32 length=0;
    u32 err=sdSize(f,length);
    trace("SD size",err,length);
    if(err||length>saveBytes)return false;
    knownLength=length;
    journal.magic=magic;journal.format=revision;journal.seq=0;journal.noItems=0;
    for(auto& slot:journal.slots)clearSlot(slot);
    bool any=false,legacy=false;
    // On hardware a request starting beyond EOF can fail even when the file
    // was just created. Read only bytes reported as present by FSFILE_GetSize.
    for(u32 at=0;at<length;at+=bankBytes){
        u32 request=length-at<bankBytes?length-at:bankBytes;
        u32 n=0;
        err=sdRead(f,at,&temp,request,n);
        trace("SD read",at,err,n,temp.seq);
        if(err||n!=request)return false;
        auto raw=reinterpret_cast<const u8*>(&temp);
        for(u32 j=0;j<n&&!any;++j)any=raw[j]!=0;
        if(n==bankBytes&&valid(temp)&&later(temp,journal)){
            copyBytes(&journal,&temp,bankBytes);
            legacy=false;
        }else if(at==0&&n>=1592){
            // Either of the old banks can survive independently.
            static Journal old;
            for(u32 j=0;j+1592<=n&&j<3184;j+=1592){
                if(importV1(old,raw+j,n-j)&&later(old,journal)){
                    copyBytes(&journal,&old,bankBytes);
                    legacy=true;
                }
            }
        }
    }
    if(legacy)journal.seq|=1u; // migrate to bank 1 before touching old data
    return !any||journal.seq;
}
static void openJournal(){
    if(loaded&&!readonly)return;
    u32 f=0;
    u32 err=sdOpen(&f,7);
    trace("SD open",err,f,bankBytes);
    if(err||!f){sdError=true;return;}
    loaded=readBanks(f);
    sdClose(f);
    sdError=readonly=!loaded;
}
static bool writeBank(u32 f){
    u32 length=0;
    u32 err=sdSize(f,length);
    if(err||length!=knownLength||length>saveBytes)return false;
    // Only extend an empty or validated file, never truncate progress.
    if(length<saveBytes){
        err=sdExtend(f,saveBytes);
        trace("SD extend",err,length,saveBytes);
        if(err||sdSize(f,length)||length!=saveBytes)return false;
        knownLength=length;
    }
    const u32 bank=(journal.seq-1)&1;
    u32 n=0;
    err=sdWrite(f,bank*bankBytes,&journal,bankBytes,n);
    trace("SD commit",err,n,bank,journal.seq);
    if(err||n!=bankBytes)return false;
    err=sdRead(f,bank*bankBytes,&temp,bankBytes,n);
    return !err&&n==bankBytes&&valid(temp)&&temp.crc==journal.crc;
}
static bool commit(){
    if(readonly||!loaded)return false;
    u32 f=0;
    u32 err=sdOpen(&f,3); // no creation of a missing file during a session
    if(err||!f){sdError=true;trace("SD failed",err);return false;}
    u32 old=journal.seq;
    if(!++journal.seq)journal.seq=2;
    journal.crc=checksum(journal);
    sdError=!valid(journal)||!writeBank(f);
    sdClose(f);
    if(sdError){journal.seq=old;journal.crc=checksum(journal);}
    return !sdError;
}
