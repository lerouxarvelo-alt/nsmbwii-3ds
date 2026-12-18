#pragma once
#include "SaveFormat.hpp"
#if TWIN_MAP_ARRIVAL
#include "Arrival.hpp"
#endif
#include "SDFile.hpp"
#include "JournalIO.hpp"
// Cover every branch to the single retail serializer, including ClearFile,
// CopyFile and the conditional save. Keep both the link bit and the condition.
static int dispatchWrite(SaveMgr* self){
    if(wii){trace("Gold write suppressed");return 0;}
    return reinterpret_cast<int(*)(SaveMgr*)>(0x3faa58)(self);
}
mw_bl(0x003f759c)
int write1(SaveMgr* m){return dispatchWrite(m);}
mw_b(0x003f7de4)
int write2(SaveMgr* m){return dispatchWrite(m);}
mw_bl(0x003f8528)
int write3(SaveMgr* m){return dispatchWrite(m);}
mw_bl(0x003f85dc)
int write4(SaveMgr* m){return dispatchWrite(m);}
mw_bleq(0x003fa280)
int write5(SaveMgr* m){return dispatchWrite(m);}
mw_b(0x003fa9d8)
int write6(SaveMgr* m){return dispatchWrite(m);}

// These two call sites are exclusive to the file manager worker. Entering
// the campaign also resets the temporary native files, without touching SD.
static Record rollbackSlot;
static int editSlot(SaveMgr* m,u8 dst,int src) {
    if(!wii) {
        if(src<0)return reinterpret_cast<int(*)(SaveMgr*,u8)>(0x3f7c50)(m,dst);
        return reinterpret_cast<int(*)(SaveMgr*,u8,u8)>(0x3fa864)(m,u8(src),dst);
    }
    if(dst>=3||src>=3||src==dst)return 1;
    auto& d=journal.slots[dst];
    copySlot(rollbackSlot,d);
    if(src<0)clearSlot(d);else copySlot(d,journal.slots[src]);
    if(!commit()){copySlot(d,rollbackSlot);return 1;}
    trace("edit profile",dst,src,d.world,journal.seq);
    if(src<0)m->clearFile(dst);else m->copyFile(u8(src),dst);
    return 0;
}
mw_bl(0x003f8540)
int eraseSlot(SaveMgr* m,u8 id){return editSlot(m,id,-1);}
mw_bl(0x003f8600)
int duplicateSlot(SaveMgr* m,u8 src,u8 dst){return editSlot(m,dst,src);}

static void bridgeOutfit(bool entering);
static u8 goldCopy[sizeof(SaveData)];
static u8 oldFile;
static bool oldQuick;
static bool enterWii(){
    openJournal();
    auto* mgr=SaveMgr::sInstance;
    if(!mgr||!mgr->getSaveData()||!loaded||readonly||!commit())return false;
    auto* save=mgr->getSaveData();
    copyBytes(goldCopy,save,sizeof(SaveData));
    oldFile=mgr->currentFileId;oldQuick=mgr->currentSaveIsQuick;
    wii=true;
    bridgeOutfit(true);
    mgr->currentFileId=0;mgr->currentSaveIsQuick=false;
    for(int i=0;i!=3;++i){
        mgr->clearFile(i);
        auto& data=save->files[i].fileNormal;
        auto& r=journal.slots[i];
        data.openingCutsceneFlag=r.active;
        if(r.active){
            data.lifeCount=r.lives?r.lives:5;
            data.world=r.world-1;
            data.powerup=r.ordinary;
            data.stockPowerup=r.extra;
            data.coinCount=r.coins;
            data.score=r.score;
        }
    }
    save->lastFileSaved=0;
    trace("Wii in",(u32)save,oldFile,save->files[0].fileNormal.lifeCount,save->files[0].fileNormal.mapPos);
    return true;
}
static void leaveWii(){
    auto* mgr=SaveMgr::sInstance;
    if(!mgr||!mgr->getSaveData())return;
    copyBytes(mgr->getSaveData(),goldCopy,sizeof(SaveData));
    mgr->currentFileId=oldFile;mgr->currentSaveIsQuick=oldQuick;
    bridgeOutfit(false);
    wii=false;
    trace("Wii out");
}
static void load(SaveMgr* mgr,u8 id,bool quick){
    if(wii&&id<3) {
        // The temporary file selects the base game's first map. The actual
        // campaign location comes from the SD record when our map appears.
        auto& data=mgr->getSaveData()->files[id].fileNormal;
        data.openingCutsceneFlag=1;
        data.world=0;
        quick=false;
    }
    mgr->loadFile(id,quick);
    if(wii) {
        profile=id<3?id:0;
        auto& record=journal.slots[profile];
        world=record.world?record.world:1;
#if TWIN_MAP_ARRIVAL
        arrival::state.select(record,id);
#endif
#if TWIN_OPENING
        if(!record.active&&id<3)movie::prepare();
#endif
        stage=1;
        trace("Wii file loaded",id,quick,state()->curWorldID,state()->curCourseSelectNodeID);
    }
}
mw_bl(0x00249eb4)
void load1(SaveMgr* m,u8 id,bool quick){load(m,id,quick);}
mw_bl(0x00249ecc)
void load2(SaveMgr* m,u8 id,bool quick){load(m,id,quick);}
