#pragma once
#include "AtlasCanvas.hpp"
#if TWIN_PANELS
#include "Panels.hpp"
#endif
#if TWIN_BLAST
#include "Blast.hpp"
#include "gfx/AnimModelBase.h"
#include "gfx/Renderer.h"
#include "sys/Allocator.h"
#include "sys/ResourceMgr.h"
#include "WiiItem.hpp"
#endif

namespace houses {
#if TWIN_BLAST
struct NativeItem {const char* name;const char* path;unsigned bytes,vertices;};
#endif
#include "HouseData.hpp"
using Canvas=AtlasCanvas<32,256,atlas>;
#if TWIN_PANELS
#include "PanelRoom.hpp"
#endif
#if TWIN_BLAST
#include "BlastRoom.hpp"
#endif
enum Room { None, Wire, Cannon };
struct Session {
    unsigned key;
    Room room;
    float z;
    unsigned ending;
    bool leaving;
#if TWIN_PANELS
    PanelRoom panels;
#endif
#if TWIN_BLAST
    BlastRoom blast;
#endif
    void start(PlayerObject* p,unsigned entry){
        key=entry;
        z=p->position.z;
#if TWIN_PANELS
        if(panels.start(entry,campaign::journal.seq))room=Wire;
#endif
#if TWIN_BLAST
        if(blast.start(entry))room=Cannon;
#endif
        if(room!=None)playSfx(SE_SYS_MINIGAME_START,p->position,false);
    }
    void advance(PlayerObject* p){
        if(room==None||leaving)return;
        if(ending){
            if(ending>1){--ending;return;}
            auto* area=BsArea::instance;
            if(area&&area->pauseState==BsArea::PauseType::NONE){
                campaign::trace("house exit",key);
                leaving=true;
                campaign::awards.ready=true;
                area->exitLevel();
            }
            return;
        }
        int score=0;
#if TWIN_PANELS
        if(room==Wire)score=panels.tick(p);
#endif
#if TWIN_BLAST
        if(room==Cannon)score=blast.tick(p);
#endif
        if(score!=0){
            campaign::trace("house result",key,score>0);
            ending=score>0?155:192;
#if TWIN_MUSIC
            wii_music::houseResult(score>0);
#else
            playSfx(SE_SYS_MINIGAME_RESULT,p->position,false);
#endif
        }
    }
};
static Session house;
static Canvas canvas;
static void clear(){
    if(!house.key)return;
#if TWIN_BLAST
    if(house.room==Cannon) {
        dynamicgfx::finishDraws();
        house.blast.clear();
    }
#endif
    canvas.close();
    house={};
}
static void tick(PlayerObject* p){
    const auto entry=campaign::levelKey();
    if(entry!=campaign::awards.key||!entry||!campaign::returning||campaign::awards.ready)return;
    auto* info=StageInfo::instance();
    if(!info||info->area!=1)return;
    if(!house.key)house.start(p,entry);
    if(house.key==entry)house.advance(p);
}
#if TWIN_BLAST
static bool direct(PlayerKey* keys,PlayerObject* p) {
    return house.room==Cannon&&house.key==campaign::levelKey()&&
           house.blast.direct(keys,p);
}
static void models(){
    if(house.room==Cannon&&house.key==campaign::levelKey()&&Renderer::instance())
        house.blast.models(house.z);
}
#endif
static void draw() {
    if(!house.room||house.key!=campaign::levelKey()||!canvas.begin())return;
#if TWIN_PANELS
    if(house.room==Wire)house.panels.draw(canvas,house.z,house.ending);
#endif
#if TWIN_BLAST
    if(house.room==Cannon)house.blast.draw(canvas,house.z,house.ending);
#endif
    canvas.finish();
}
} // namespace houses
