#include "WiiClamp.hpp"
#include "WiiClampData.hpp"
#include <cassert>

using namespace wii_clamp;
// Slide a closed interval across every site in each source zone. The
// maximum is reached with its left edge at one of these coordinates.
struct Peak { unsigned rows, prizes, coins; };
constexpr Peak capacity(unsigned width) {
    Peak peak{};
    for(const auto& edge : sites) {
        if(edge.key != 0x104)continue;
        Peak n{};
        for(const auto& s : sites) {
            if(s.key != edge.key || s.zone != edge.zone ||
               s.x < edge.x || unsigned(s.x - edge.x) > width)continue;
            ++n.rows;
            n.prizes += s.coins() ? 2 : 1;
            n.coins += s.coins() ? 2 : 0;
        }
        if(n.rows > peak.rows)peak.rows = n.rows;
        if(n.prizes > peak.prizes)peak.prizes = n.prizes;
        if(n.coins > peak.coins)peak.coins = n.coins;
    }
    return peak;
}

int main() {
    constexpr unsigned view = 496;
    constexpr auto draw = capacity(view + 2 * View::shellPadding);
    constexpr auto rewards = capacity(view + 2 * View::prizePadding);
    // With a swimmer on either edge, union the camera and player windows.
    constexpr auto edgeRewards = capacity(view + View::prizePadding + 230);
    constexpr auto updates = capacity(view + View::shellPadding + 344);
    static_assert(draw.rows == 4 && draw.rows <= modelRows);
    static_assert(updates.rows == 5);
    static_assert(rewards.prizes == 8 && rewards.coins == 8);
    static_assert(edgeRewards.prizes == 9 && edgeRewards.coins == 8);
    static_assert(edgeRewards.prizes <= updates.rows * prizesPerShell);
    static_assert(sizeof(frames) / sizeof(*frames) == 301);
    static_assert(sizeof(sites) / sizeof(*sites) == 13);
    constexpr View reef{4080,4576,-560,-262};
    static_assert(reef.shows(4080-38,-380) && reef.shows(4576+38,-380));
    static_assert(reef.shows(4328,-645) && reef.shows(4328,-260));
    static_assert(reef.near(4576+15,16) && !reef.near(4576+17,16));
    static_assert(!reef.shows(4080-49,-380) && !reef.shows(4328,-657));
    static_assert(!reef.shows(4576+49,-380) && !reef.shows(4328,-249));
    int fallers = 0, pairs = 0;
    for(const auto& s : sites) {
        Cycle c{};
        c.start(s);
        if(s.falls()) {
            ++fallers;
            assert(c.phase == Cycle::Sinking);
            for(int n = 0; n < 50; ++n)c.tick();
            assert(c.fallSpeed == 2.f / 3 && c.y < s.base());
            c.enter(Cycle::Shut);
            for(int n = 0; n < 121; ++n)c.tick();
        }
        pairs += s.coins();
        for(int i = 0; i < 4; ++i) {
            assert(c.phase == Cycle::Showing && c.age == 0 && c.accessible());
            int rewards=0, warnings=0, strikes=0;
            for(int t = 0; t < 333; ++t) {
                assert(c.frame() < 301);
                rewards += c.accessible();
                warnings += c.phase == Cycle::Signal;
                strikes += c.closingOn(0,c.y+24);
                assert(!c.closingOn(40,c.y+24));
                assert(!c.closingOn(0,c.y+60));
                c.tick();
            }
            assert(rewards == 206);
            assert(warnings == 150 && strikes == 5);
        }
    }
    assert(fallers == 7 && pairs == 7);
}
