#pragma once
// Include after Campaign.hpp when installing optional course backdrops.
// CourseBgInfoMgr compares "dv_%s" against a fixed table of 75 environments.
// Preserve that index even though DistantViewMgr opens an alternate model.
namespace wii_weather {
struct View {
    const char* alias;
    const char* native;
};
static constexpr View views[] = {
    {"WGrass","Nohara"},
#if TWIN_OPENING_VIEW
    {"WStart_Castle","Nohara_Castle"},
    {"WDeep","Chika"},
    {"WVein","Chika"},
    {"WEntry","Nohara"},
    {"WPlain","Nohara"},
    {"WField","Nohara"},
    {"WCloud","Nohara"},
    {"WShore","Nohara"},
    {"WIslet","Nohara"},
    {"WReefs","Suichu"},
    {"WAtoll","Suichu"},
    {"WStone","Toride"},
    {"WStoneCourt","Boss_Normal"},
    {"WSky","Sora_Kinoko"},
    {"WAir","Sora_Block_Ue"},
    {"WSix","Sora_Block_Ue"},
    {"WCastleFire","Shiro_Yogan"},
    {"WBrickCourt","Boss_Normal"},
    {"WKeep","Shiro"},
#endif
    {"WCave","Chika"},
    {"WCoral","Suichu"},
    {"WBeach","Kaigan"},
    {"WRok","Gake"},
    {"WSnowTop","Setsugen"},
    {"WFirePeaks","Kazan_soto"},
    {"WDunes","Sabaku"},
    {"WGrove","Jungle"},
};

static const char* nativeName(const char* name) {
    if (!name || name[0] != 'W') return name;
    for (const auto& view : views) {
        const char* a = name;
        const char* b = view.alias;
        while (*b && *a == *b) { ++a; ++b; }
        if (!*a && !*b) return view.native;
    }
    return name;
}

#ifndef WIIBG_HOST_TEST
// Only the CourseBgInfoMgr lookup passes through this call. File loading,
// scene model names and native course data remain unchanged.
mw_bl(0x001C7C1C)
int formatEnvironment(void* out, const char* format, const char* name) {
    using Format = int(*)(void*, const char*, ...);
    return reinterpret_cast<Format>(0x00467730)(
        out, format, campaign::levelKey() ? nativeName(name) : name);
}
#endif
}

#if TWIN_OPENING_VIEW && !defined(WIIBG_HOST_TEST)
#include "WiiOpeningView.hpp"
#endif
