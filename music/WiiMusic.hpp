#pragma once
// Include once after Campaign.hpp when TWIN_MUSIC is enabled.
// Only Gold's NW stream reader and course-select song lookup call these hooks.
namespace wii_music {

enum Scope : unsigned char { Common, Ship, Arena, Peach };
struct Route {
    const char* filename;
    const wchar_t* replacement;
    unsigned char id;
    Scope scope;
};

#define MUSIC_ROUTE(scope,id,slot,channels,alias,source) \
    {#slot ".bcstm", L"rom:/Sound/Twin/" alias L".bcstm", id, scope},
static constexpr Route routes[] = {
#include "MusicRoutes.inc"
};
#undef MUSIC_ROUTE

static bool match(const wchar_t*& p, const char* text) {
    while (*text) {
        if (*text == '/') {
            if (*p != '/' && *p != '\\') return false;
            do { ++p; } while (*p == '/' || *p == '\\');
        } else {
            if (*p != *text) return false;
            ++p;
        }
        ++text;
    }
    return true;
}

static const Route* route(unsigned key, const wchar_t* path) {
    unsigned world = key >> 8;
    if (world < 1 || world > 9 || !path || !match(path, "rom:/Sound/stream/STRM_BGM_"))
        return nullptr;
#if TWIN_CINEMA
    if(auto reel=campaign::movie::current()){
        auto* next=path;
        static constexpr Route opening={"SELECT_W9.bcstm",L"rom:/Sound/TwinStory/Opening.bcstm",0x3a,Common};
        static constexpr Route ending={"SELECT_W6.bcstm",L"rom:/Sound/TwinStory/Ending.bcstm",0x37,Common};
        static constexpr Route after={"SELECT_W5.bcstm",L"rom:/Sound/TwinStory/Epilogue.bcstm",0x36,Common};
        const auto& r=reel==campaign::movie::Rescue?ending:reel==campaign::movie::After?after:opening;
        if(match(next,r.filename)&&!*next)return &r;
    }
#endif
#if TWIN_CREDITS
    if(key==0x012a){
        auto* next=path;
        static constexpr Route credits={"CHIJOU.bcstm",L"rom:/Sound/TwinStory/Credits.bcstm",0x01,Common};
        if(match(next,credits.filename)&&!*next)return &credits;
    }
#endif
    unsigned stage = key & 255;
    Scope wanted = stage == 38 ? Ship : (stage >= 33 && stage <= 35 ? Arena : Common);
    if (key == 0x0129) wanted = Peach;
    const Route* fallback = nullptr;
    for (const auto& row : routes) {
        const auto* p = path;
        if (row.filename[0] != *p || !match(p, row.filename) || *p) continue;
        if (row.scope == wanted) return &row;
        if (row.scope == Common) fallback = &row;
    }
    return fallback;
}

#ifndef TWIN_MUSIC_TEST
static unsigned tryOpen(void* file, const wchar_t* path, unsigned mode) {
    return reinterpret_cast<unsigned(*)(void*,const wchar_t*,unsigned)>(0x0013FC70)(file,path,mode);
}
static const char* soundName(void* manager, unsigned id) {
    return reinterpret_cast<const char*(*)(void*,unsigned)>(0x001390BC)(manager,id);
}
static unsigned current(void* manager) {
    return reinterpret_cast<unsigned(*)(void*)>(0x00139C08)(manager);
}
static void* player() { return *reinterpret_cast<void**>(0x005E30B0); }
static void* mixer() { return *reinterpret_cast<void**>(0x005E3058); }
// Returning directly from a cleared level can bypass Gold's track-name
// query. Start the expected stream once if the original state skipped it.
static inline void ensureMapSong(unsigned world){
    if(world<1||world>9||!campaign::levelKey())return;
    auto* manager=player();
    if(!manager)return;
    unsigned id=0x01000031u+world;
    if(current(manager)==id)return;
    const char* name=soundName(manager,id);
    if(!name||!*name)return;
    bool ok=reinterpret_cast<bool(*)(void*,const char*,int)>(0x139c98)(manager,name,0);
#ifdef TWIN_DEBUG
    campaign::trace("music resume",id,current(manager),ok);
#else
    (void)ok;
#endif
}
// The coin fanfare path uses the independent handle at SoundRelated + 0x60.
// The normal map/course stream owns +0x2C and continues across this call.
static void playFanfare(void* manager, unsigned id) {
    reinterpret_cast<void(*)(void*,unsigned,unsigned)>(0x00211694)(manager, id, 0);
}
static void volume(void* manager, bool mounted) {
    reinterpret_cast<void(*)(void*,unsigned,float,unsigned)>(0x00211B8C)(
        manager, 2, mounted ? 1.0f : 0.0f, 5);
}
#endif

// Invoke once at the result transition on the main game thread. The native
// player owns the handle and will stop the preceding fanfare if it overlaps.
static inline void cue(unsigned id) {
    unsigned world = campaign::levelKey() >> 8;
    if (world < 1 || world > 9) return;
    void* manager = mixer();
    if (!manager || !player()) return;
    playFanfare(manager, 0x01000000u | id);
#ifdef TWIN_DEBUG
    campaign::trace("musicCue", id, world);
#endif
}
static inline void houseResult(bool won) { cue(won ? 0x52 : 0x53); }
static inline void starCoins(bool all) { cue(all ? 0x5C : 0x5B); }

// This word only marks a successful open of a replacement with a drum pair.
// It carries no pointers, and the audio worker never calls a player function.
static unsigned drumID;
static bool drums(unsigned id) {
    return (id >= 1 && id <= 4) || (id >= 9 && id <= 12) || id == 17 || id == 18;
}

static unsigned openSong(void* file, const wchar_t* path, unsigned mode) {
    const unsigned key = campaign::levelKey();
    if (!key) __atomic_store_n(&drumID, 0, __ATOMIC_RELAXED);
    if (mode == 1) {
        if (const auto* row = route(key, path)) {
            unsigned result = tryOpen(file, row->replacement, mode);
            bool loaded = !(result & 0x80000000u);
            if (drums(row->id))
                __atomic_store_n(&drumID, (loaded && row->scope == Common) ? (0x01000000u | row->id) : 0, __ATOMIC_RELAXED);
#ifdef TWIN_DEBUG
            // The regular campaign trace buffer belongs to the game thread.
            char line[] = "WXG music --- ok\n";
            for (unsigned i = 0; i < 3; ++i) line[10 + i] = char(row->replacement[16 + i]);
            if (!loaded) { line[14] = 'n'; line[15] = 'o'; }
            svcOutputDebugString(line, sizeof(line) - 1);
#endif
            if (loaded) return result;
        }
    }
    return tryOpen(file, path, mode);
}

// Two native paths share the same TryOpenFile contract. Keep their original
// error handling by returning the native result after a missing-file retry.
mw_bl(0x0019AD60)
unsigned openStream(void* file, const wchar_t* path, unsigned mode) {
    return openSong(file, path, mode);
}
mw_bl(0x0019ADF4)
unsigned openStreamChecked(void* file, const wchar_t* path, unsigned mode) {
    return openSong(file, path, mode);
}

// Native course select consults the physical world table twice, once to
// get the song name and again to avoid restarting an already playing song.
// The two calls are synchronous. Keep the physical world and saves intact.
static unsigned physicalID, targetID;
mw_bl(0x0028B790)
const char* mapName(void* manager, unsigned id) {
    unsigned world = campaign::levelKey() >> 8;
#if TWIN_CINEMA
    if(auto reel=campaign::movie::current())world=campaign::movie::soundtrack(campaign::movie::Reel(reel));
#endif
    physicalID = id;
    targetID = (world >= 1 && world <= 9) ? 0x01000031u + world : 0;
#ifdef TWIN_DEBUG
    if (targetID) campaign::trace("musicMap", world, id, targetID);
#endif
    return soundName(manager, targetID ? targetID : id);
}
mw_bl(0x0028B7B0)
unsigned mapCurrent(void* manager) {
    unsigned playing = current(manager);
    unsigned target = targetID;
    targetID = 0;
    if (!target || !campaign::levelKey()) return playing;
    return playing == target ? physicalID : 0;
}

// Call from the game thread following the rider update. Gold resets track
// levels as streams start and on gold-ring transitions, so reassert the mix
// occasionally. Never touch a non-Wii stream or the Bowser phase crossfade.
static inline void updateRider(bool mounted) {
    static unsigned last;
    static bool on;
    static unsigned refresh;
    unsigned id = __atomic_load_n(&drumID, __ATOMIC_RELAXED);
    if (!id || !campaign::levelKey()) { last = 0; refresh = 0; on = false; return; }
    if (id == last && on == mounted && refresh) { --refresh; return; }
    auto* sound = player();
    auto* tracks = mixer();
    if (!sound || !tracks || current(sound) != id) {
        last = 0;
        refresh = 0;
        return;
    }
    volume(tracks, mounted);
#ifdef TWIN_DEBUG
    if (last != id || on != mounted) campaign::trace("musicRide", id, mounted);
#endif
    refresh = (last == id ? 20 : 5);
    last = id;
    on = mounted;
}

} // namespace wii_music
