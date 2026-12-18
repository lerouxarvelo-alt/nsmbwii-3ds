// Host-only checks for the optional battles. No game headers or art are used.
#include "Core.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace exclusive;

static Body player(float x = 112, float y = 0) {
    return {{x, y}, 7, 22, 0, 0, 0, false, false, false, false};
}

static bool emitted(const Output& out, Signal expected) {
    assert(out.count <= sizeof(out.events) / sizeof(Event));
    for (unsigned i = 0; i != out.count; ++i)
        if (out.events[i].signal == expected) return true;
    return false;
}

static void finish(State& state, Body body) {
    assert(state.hits == 3 && state.defeat == 1);
    int finishes = 0;
    for (unsigned i = 1; i <= 122; ++i) {
        auto out = state.step(body);
        if (emitted(out, Signal::Finish)) ++finishes;
        assert(!out.move && out.damage == Hazard::None);
        assert(out.clear == (i == 122));
    }
    assert(finishes == 1 && !state.visible());
    // The adapter sets done once Gold accepts the request.
    state.done = true;
    for (int i = 0; i < 120; ++i) {
        auto out = state.step(body);
        assert(!out.clear && out.count == 0 && !out.move);
    }
    state.start(state.kind);
    assert(!state.hits && !state.age && !state.stun && !state.done);
}

static void stomps(Fight kind) {
    State state{};
    state.start(kind);
    Body body = player();
    body.invincible = true;
    for (int damage = 1; damage <= 3; ++damage) {
        // Wait through hurt cooldown and the next appearance.
        while (state.cooldown || (kind == Fight::Mage && state.cycle < 20)) {
            body = player();
            body.invincible = true;
            state.step(body);
            assert(state.age < 1000);
        }
        auto next = state;
        next.step(player());
        body = player(next.boss.x, next.boss.y + (kind == Fight::Mage ? 32 : 24));
        body.vy = 1;
        assert(!emitted(state.step(body), Signal::Hit));
        body.vy = -1;
        body.jump = true;
        auto out = state.step(body);
        assert(emitted(out, Signal::Hit) && out.jump > 4 && out.move);
        assert(state.hits == unsigned(damage));
        Output extra{};
        state.hit(extra);
        assert(extra.count == 0 && state.hits == unsigned(damage));
    }
    finish(state, body);
}

static void magic() {
    State state{};
    state.start(Fight::Mage);
    Body body = player();
    int charges = 0, casts = 0, warps = 0;
    for (int i = 0; i < 179; ++i) {
        auto out = state.step(body);
        charges += emitted(out, Signal::Charge);
        casts += emitted(out, Signal::Cast);
        warps += emitted(out, Signal::Warp);
    }
    assert(charges == 1 && casts == 1 && warps == 2 && state.round == 1);
    state.start(Fight::Mage);
    auto block = state.platform(2);
    body = player(block.x, block.y);
    body.boost = true;
    Output ride{};
    state.ride(ride, body);
    assert(ride.move && ride.foot.x == block.x - .5f && ride.jump > 0);
    state.shot = {{block.x, block.y - 11}, {}, 2};
    Output cast{};
    state.attack(cast, player(), true);
    assert(emitted(cast, Signal::Spawn) && emitted(cast, Signal::Burst));
    assert(state.vanish[2] == 217 && !state.shot.ticks);
    for (int i = 0; i < 217; ++i) {
        Output out{};
        state.ride(out, body);
        assert(!out.move);
    }
    assert(!state.vanish[2]);
}

static void duel() {
    State state{};
    state.start(Fight::Duel);
    auto body = player();
    body.dx = -1;
    body.boost = true;
    auto start = state.step(body);
    assert(start.seat && start.move && emitted(start, Signal::Dash));
    body.boost = false;
    bool shock = false;
    for (int i = 0; i < 10; ++i) {
        auto out = state.step(body);
        if (out.damage == Hazard::Shock) shock = true;
    }
    assert(shock);
    state.start(Fight::Duel);
    for (int i = 0; i < 3; ++i) {
        while (state.cooldown) state.step(player());
        // A dash into the vehicle should produce a hit on wall impact.
        state.driver = {288, 60};
        state.drift = {};
        state.boss = {321, 60};
        state.thrust = 0;
        bool scored = false;
        for (int frame = 0; frame < 30; ++frame) {
            body = player();
            body.dx = 1;
            body.boost = frame == 0;
            auto out = state.step(body);
            if (emitted(out, Signal::Hit)) {
                scored = true;
                assert(emitted(out, Signal::Crash));
                break;
            }
        }
        assert(scored);
    }
    finish(state, body);
}

static void bombs() {
    State state{};
    state.start(Fight::Bomb);
    auto body = player();
    for (int i = 0; i < 3; ++i) {
        while (state.cooldown) state.step(body);
        while (!state.timer || state.bomb.y > 13) {
            state.step(body);
            assert(state.age < 1200);
        }
        assert(!state.rising);
        body.groundPound = true;
        assert(emitted(state.step(body), Signal::Launch));
        body.groundPound = false;
        for (int j = 0; j < 20 && !state.cooldown; ++j) state.step(body);
        assert(state.hits == unsigned(i + 1));
    }
    finish(state, body);
    state.start(Fight::Bomb);
    bool burst = false;
    for (int i = 0; i < 460; ++i) {
        auto out = state.step(body);
        if (emitted(out, Signal::Burst) && !state.timer) burst = true;
    }
    assert(burst && !state.hits);
}

static void endurance(Fight kind) {
    State state{};
    state.start(kind);
    auto body = player();
    body.invincible = true;
    for (int frame = 0; frame < 36000; ++frame) {
        auto out = state.step(body);
        assert(!out.clear && out.damage == Hazard::None && !state.hits);
        assert(out.count <= 10 && state.pose <= (kind == Fight::Mage ? 5 : 4));
        assert(std::isfinite(state.boss.x) && std::isfinite(state.boss.y));
        assert(state.showScale() >= 0 && state.showScale() <= 1);
        assert(state.slab < slabCount);
        if (out.seat) assert(out.foot.x >= leftWall && out.foot.x <= rightWall);
    }
}

int main() {
    static_assert(fromKey(0x816) == Fight::Mage);
    static_assert(fromKey(0x426) == Fight::Fire);
    static_assert(fromKey(0x626) == Fight::Duel);
    static_assert(fromKey(0x826) == Fight::Bomb);
    static_assert(fromKey(0x818) == Fight::None);
    magic();
    stomps(Fight::Mage);
    stomps(Fight::Fire);
    duel();
    bombs();
    for (auto id = 1u; id <= 4; ++id) endurance(static_cast<Fight>(id));
    std::puts("All four battle simulations passed.");
}
