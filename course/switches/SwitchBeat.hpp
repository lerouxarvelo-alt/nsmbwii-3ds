#pragma once

// The original P countdown runs at 60 ticks per cue, switching to its
// warning cue for the final three beats. Gold's ordinary event timers
// keep their own 64-frame cadence.
namespace switch_beat {
enum : unsigned { expired=1, warning=2, tick=4 };

static unsigned cadence(unsigned before,unsigned after,unsigned events,unsigned status) {
    if(!after || before!=after+1 || ((events|status)&expired))return status;
    unsigned old=after%64?0:after<=192?warning:tick;
    unsigned cue=after%60?0:after<=180?warning:tick;
    // Flags already raised by updateFlags() belong to other events.
    return (status&~old)|events|cue;
}
}

#ifndef TWIN_SWITCH_BEAT_HOST
#include "course/SwitchFlagMgr.h"
#include "course/Course.h"
#include "player/PlayerMgr.h"
#include "scene/ScCourse.h"
#include "sys/Common.h"

namespace switch_beat {
static_assert(sizeof(SwitchFlagMgr)==0x930,"Unexpected Gold switch manager");
static bool eligible(SwitchFlagMgr* mgr) {
    if(isPaused || mgr!=SwitchFlagMgr::instance() || !campaign::levelKey() ||
       !ScCourse::instance())return false;
    auto* stage=StageInfo::instance();
    auto* players=PlayerMgr::instance();
    if(!stage || stage->area>=4 || !players || players->numPlayers()!=1)return false;
    auto* p=players->getPlayer(0);
    return p && p->isActorActive() && !p->isDeleteRequested() && !p->deleteLater &&
        !p->isInDemo && !p->isStatus(PlayerStatus::cInsideDokan) &&
        !p->isStatus(PlayerStatus::cStopExecute) && !p->isStatus(PlayerStatus::cDemoControl);
}

// Gold stores the enabled button mask and three signed countdowns as
// consecutive words at 0x91c. Status and pause follow at 0x92c.
struct Snapshot {
    const unsigned char* bytes;
    unsigned word(unsigned i) const {
        return unsigned(bytes[i]) | (unsigned(bytes[i+1])<<8) |
               (unsigned(bytes[i+2])<<16) | (unsigned(bytes[i+3])<<24);
    }
    bool single() const {return word(0x91c)==1 && !bytes[0x92d];}
    unsigned timer() const {return word(0x920);}
};
}

// Let Gold perform all countdown, pause, BGM, conversion and expiry
// work. Intercept only the sound flag before the original audio dispatch.
mw_bl(0x002a8958)
void twinSwitchBeat(SwitchFlagMgr* mgr) {
    if(!mgr)return;
    auto* bytes=reinterpret_cast<unsigned char*>(mgr);
    switch_beat::Snapshot current{bytes};
    const unsigned before=current.timer();
    const unsigned events=bytes[0x92c];
    const bool active=current.single() && before>1 && before<=540 && switch_beat::eligible(mgr);
    mgr->updateSwitches();
    if(!active || !current.single())return;
    const unsigned status=bytes[0x92c];
    bytes[0x92c]=switch_beat::cadence(before,current.timer(),events,status);
}
#endif
