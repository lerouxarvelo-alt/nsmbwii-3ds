// Standalone route and mixer tests. No game files or ARM emulator required.
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

#define mw_bl(address)
#define TWIN_MUSIC_TEST
#define TWIN_DEBUG

namespace campaign {
unsigned key;
unsigned levelKey() { return key; }
void trace(const char*, unsigned=0, unsigned=0, unsigned=0, unsigned=0) {}
}

static std::string message;
void svcOutputDebugString(const char* s, int n) { message.assign(s, n); }

namespace wii_music {
unsigned playing, requested, writes, cueID;
void playFanfare(void*, unsigned id) { cueID = id; }
bool missing, muted, ready = true;
std::vector<std::wstring> opens;
unsigned tryOpen(void*, const wchar_t* path, unsigned) {
    opens.emplace_back(path);
    if (opens.back().find(L"/Twin/") == std::wstring::npos) return 17;
    return missing ? 0x88000000u : 0;
}
const char* soundName(void*, unsigned id) { requested = id; return "world"; }
unsigned current(void*) { return playing; }
void* player() { return ready ? &playing : nullptr; }
void* mixer() { return ready ? &writes : nullptr; }
void volume(void*, bool mounted) { ++writes; muted = !mounted; }
}

#include "WiiMusic.hpp"

int main() {
    using namespace wii_music;
    using campaign::key;
    unsigned count = 0;
    for (const auto& row : routes) {
        key = row.scope == Ship ? 0x426 : (row.scope == Arena ? 0x321 : 0x101);
        if (row.scope == Peach) key = 0x129;
        std::wstring path = L"rom:/Sound/stream/STRM_BGM_";
        for (auto p = row.filename; *p; ++p) path += wchar_t(*p);
        assert(route(key, path.c_str()) == &row);
        assert(!route(0, path.c_str()));
        assert(!route(0xa01, path.c_str()));
        assert(!route(key, (path + L".old").c_str()));
        assert(!route(key, (L"sdmc:/" + path).c_str()));
        opens.clear();
        missing = false;
        assert(openStream(nullptr, path.c_str(), 1) == 0);
        assert(opens.size() == 1 && opens.front() == row.replacement);
        assert(message.substr(14) == "ok\n");
        for (int i = 0; i < 3; ++i) assert(message[10 + i] == row.replacement[16 + i]);
        opens.clear();
        missing = true;
        assert(openStreamChecked(nullptr, path.c_str(), 1) == 17);
        assert(opens.size() == 2 && opens.front() == row.replacement && opens.back() == path);
        assert(message.substr(14) == "no\n");
        opens.clear();
        assert(openStream(nullptr, path.c_str(), 2) == 17);
        assert(opens.size() == 1 && opens.front() == path);
        opens.clear();
        key = 0;
        assert(openStream(nullptr, path.c_str(), 1) == 17);
        assert(opens.size() == 1 && opens.front() == path);
        ++count;
    }
    for (unsigned world = 1; world <= 9; ++world) {
        key = world << 8;
        unsigned target = 0x01000031u + world;
        for (unsigned slot = 0x01000032; slot <= 0x0100003a; ++slot) {
            playing = target;
            mapName(nullptr, slot);
            assert(requested == target && mapCurrent(nullptr) == slot);
            playing = target + 1;
            mapName(nullptr, slot);
            assert(requested == target && mapCurrent(nullptr) != slot);
        }
    }
    key = 0;
    playing = 0x01000034;
    mapName(nullptr, 0x01000035);
    assert(requested == 0x01000035 && mapCurrent(nullptr) == playing);
    key = 0x101;
    assert(!route(key, nullptr));
    assert(!route(key, L"rom:/Sound/BigRedSound.bcsar"));
    assert(!route(key, L"rom:/Sound/stream/STRM_BGM_TITLE.bcstm"));
    assert(!route(key, L"rom:/Sound/stream/STRM_BGM_MENU.bcstm"));
    assert(!route(key, L"rom:/Sound/Twin/C01.bcstm"));
    const auto* song = L"rom:/Sound//stream/STRM_BGM_CHIJOU.bcstm";
    assert(route(key, song)->id == 1);
    playing = 0x01000001;
    missing = true;
    openStream(nullptr, song, 1);
    updateRider(true);
    assert(!writes);
    missing = false;
    openStreamChecked(nullptr, song, 1);
    ready = false;
    updateRider(true);
    assert(!writes);
    ready = true;
    updateRider(true);
    assert(writes == 1 && !muted);
    updateRider(true);
    assert(writes == 1);
    updateRider(false);
    assert(writes == 2 && muted);
    playing = 0x01000025;
    updateRider(true);
    assert(writes == 2);
    playing = 0x01000001;
    updateRider(true);
    assert(writes == 3 && !muted);
    key = 0;
    updateRider(false);
    assert(writes == 3);
    openStream(nullptr, song, 1);
    key = 0x101;
    updateRider(true);
    assert(writes == 3);
    key = 0;
    houseResult(true);
    starCoins(false);
    assert(cueID == 0);
    key = 0x11A;
    ready = false;
    houseResult(false);
    assert(cueID == 0);
    ready = true;
    houseResult(true);
    assert(cueID == 0x01000052);
    houseResult(false);
    assert(cueID == 0x01000053);
    key = 0x804;
    starCoins(false);
    assert(cueID == 0x0100005b);
    starCoins(true);
    assert(cueID == 0x0100005c);
    assert(playing == 0x01000001);
    std::printf("%u routes, 81 world mappings, native fallback, fanfare and drum mix passed\n", count);
}
