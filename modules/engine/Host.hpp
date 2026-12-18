#pragma once
#include "course/CourseActorMgr.h"
#include "gfx/M2d.h"
#include "course/TileMgr.h"
#include "player/PlayerMgr.h"
#include "scene/ScCourse.h"
#include "scene/ScCourseSelect.h"
#include "sound/SoundId.h"
#include "sys/Common.h"
#include "item/ItemMgr.h"
#include "nn/gx.h"
#include "Copy.hpp"
namespace host {
static bool active;
static PlayerObject* player(){
    auto* mgr=PlayerMgr::instance();
    if(!active||!mgr||mgr->numPlayers()!=1||!ScCourse::instance())return nullptr;
    return mgr->getPlayer(0);
}
static bool script(PlayerObject* p){
    return p->isInDemo||p->isStatus(PlayerStatus::cStopExecute)||
        p->isStatus(PlayerStatus::cInsideDokan)||p->isStatus(PlayerStatus::cGoalPoleTouched)||
        p->isStatus(PlayerStatus::cOutOfPlay)||p->isStatus(PlayerStatus::cDemoControl);
}
static bool ready(PlayerObject* p){
    return p&&PlayerMgr::instance()&&PlayerMgr::instance()->numPlayers()==1&&
        ScCourse::instance()&&p->isActorActive()&&!p->isDeleteRequested()&&
        !p->deleteLater&&CourseActorMgr::instance()&&TileMgr::instance;
}
}
#if TWIN_PICKER
#include "Picker.hpp"
#endif
#if TWIN_MAP
#if TWIN_BLAST
#include "DynamicGfx.hpp"
#else
namespace dynamicgfx {inline void finishDraws(){nngxWaitCmdlistDone();}}
#endif
#include "Campaign.hpp"
#if TWIN_TOWERS
#include "course/Course.h"
#include "course/ProfileId.h"
#include "Tower.hpp"
#if TWIN_LARRY_RETREAT
#include "WiiLarryRetreat.hpp"
#endif
#if TWIN_LARRY_CLIPS
#include "WiiLarryClips.hpp"
#endif
#if TWIN_LARRY_SHOTS
#include "WiiLarryShots.hpp"
#endif
#if TWIN_LARRY_SHELL
#include "WiiLarryShell.hpp"
#endif
#if TWIN_BOSS_OUTROS
#include "BossOutro.hpp"
#endif
#endif
#if TWIN_BACKDROPS
#include "Weather.hpp"
#endif
#if TWIN_MUSIC
#include "WiiMusic.hpp"
#endif
namespace campaign {
static void takeOutfit(Record& r){r.costume=r.item=0;}
static void giveOutfit(const Record&){}
static void bridgeOutfit(bool){}
}
#if TWIN_TERRAIN
#include "course/Course.h"
#include "SuitCore.hpp"
#include "WiiTerrain.hpp"
#endif
#else
namespace campaign {static bool anyItem(){return true;}}
#endif
#include "Extensions.hpp"
#if TWIN_PANELS || TWIN_BLAST
#include "HouseGame.hpp"
mw_pre(0x0042B368)
void bonusDraw(){houses::draw();}
#endif
#if TWIN_BLAST
mw_bl(0x002E3AE4)
void bonusSetup(){
    houses::BlastRoom::fetch(ResourceMgr::instance);
    ResourceMgr::loadCourseMergedModelResources();
}
mw_bl(0x001C55E8)
fBase::Result bonusModels(fBase* actor) {
    if(actor&&actor==host::player())houses::models();
    return reinterpret_cast<fBase::Result(*)(fBase*)>(0x001C701C)(actor);
}
#if !TWIN_SPIN
mw_bl(0x001FF354)
void bonusControls(PlayerKey* keys){
    keys->execute();
    auto* p=host::player();
    if(!isPaused&&p&&keys==&p->key&&!host::script(p))houses::direct(keys,p);
}
#endif
#endif
#if TWIN_SPIN
#include "Spin.hpp"
#endif
namespace host {
static void clear(){
    active=false;
#if TWIN_PICKER
    picker_ui::panel={};
#endif
#if TWIN_SPIN
    turn::clear();
#endif
#if TWIN_PANELS || TWIN_BLAST
    houses::clear();
#endif
    extensions::clear();
}
mw_pre(0x0042bc7c)
void leave(){
    clear();
#if TWIN_BLAST
    houses::BlastRoom::unload(ResourceMgr::instance);
#endif
}
mw_pre(0x002637a8)
void tick(PlayerObject* p){
    if(isPaused)return;
    if(!ready(p)){if(active)clear();return;}
    active=true;
#if TWIN_TOWERS
    tower::tick(p);
#if TWIN_LARRY_SHOTS
    larry_shots::tick();
#endif
#endif
    bool blocked=script(p);
#if TWIN_PICKER
    picker_ui::frame(p,campaign::anyItem(),blocked);
#endif
#if TWIN_SPIN
    turn::frame(p);
#endif
    if(blocked)return;
#if TWIN_MAP
    campaign::startPower(p);
#if TWIN_PANELS || TWIN_BLAST
    houses::tick(p);
#endif
#endif
#if TWIN_TERRAIN
    outfit::Contact contact={};
    contact.floor=p->isNowBgCross(BgCross::cFoot);contact.dx=p->speedX;
    contact.dy=p->speed.y;contact.swim=p->isStatus(PlayerStatus::cSwim);
    wii_terrain::apply(p,contact);
#endif
    extensions::tick(p);
}
#if TWIN_PICKER || TWIN_MAP
mw_pre(0x0047d550)
void hud(m2d::EmbedLayoutBase_c* layout){
    if(!layout||!layout->layout.rootPane)return;
#if TWIN_MAP
    campaign::layout(layout);
#endif
#if TWIN_PICKER
    if(active)picker_ui::paint(layout,campaign::anyItem());
#endif
}
#endif
}
