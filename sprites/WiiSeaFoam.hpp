#pragma once

// Wii t317. Positions are game units, positive Y points up. The jet
// directions are the low two bits of t161 rather than player directions.
namespace wii_sea_fx {
constexpr unsigned poolSize = 500;
constexpr unsigned breathSlots = 20;
constexpr unsigned jetFirst = 10;

struct Site {
    unsigned short key;
    unsigned char area, zone;
};

// Same add-with-carry stream as Wii main.dol 0x80161460. Use a local
// state so a visual effect cannot consume rolls used by gameplay.
struct Random {
    unsigned state;
    unsigned next() {
        const unsigned long long v = state * 1664525ull + 1013904223u;
        state = unsigned(v) + unsigned(v >> 32);
        return state;
    }
    float unit() { return (next() >> 9) * (1.f / 8388608.f); }
    float spread() { return 24.f * (unit() - .5f); }
};

struct Point { float x, y; };

// Gold's three enemy skeletons place "mouth" directly under "skl_root".
// Some versions also have an identity parent. Their animated local
// transforms remain populated when the cached world joint is identity.
struct Joint {
    float x, y, z;
};
inline Point mouth(const float root[3][4], const float model[3][4],
                   Joint position, Joint scale) {
    const auto axis = [position](const float row[4]) {
        return row[0]*position.x + row[1]*position.y + row[2]*position.z + row[3];
    };
    const float x = axis(root[0])*scale.x;
    const float y = axis(root[1])*scale.y;
    const float z = axis(root[2])*scale.z;
    return {model[0][0]*x + model[0][1]*y + model[0][2]*z + model[0][3],
            model[1][0]*x + model[1][1]*y + model[1][2]*z + model[1][3]};
}

struct Breath {
    float x, y, z;
    bool initialized;

    bool ready(unsigned id, unsigned frame, bool swimming, float nx, float ny, float nz) {
        const bool breathe = initialized && swimming;
        const float dx = nx - x, dy = ny - y, dz = nz - z;
        x = nx; y = ny; z = nz; initialized = true;
        if (!breathe || ((frame + 7*id) & 32)) return false;

        // d_enemies 0x300b8..0x30160. The squared speed also sets how
        // many consecutive ticks are in the short exhalation window.
        const float q = (dx*dx + dy*dy + dz*dz) / 6.25f;
        const float speed = q < 1.f ? q : 1.f;
        unsigned period = unsigned(90.f * (1.f - speed));
        if (period < 1) period = 1;
        if (frame & 24) period *= 2;
        if (frame & 127) period /= 2;
        // PPC divwu by zero returns an unusable quotient. Do not divide
        // by zero on ARM when the shortest period is halved a second time.
        const unsigned phase = period ? frame % period : frame;
        return phase <= unsigned(20.f * speed);
    }
};

// Enemy emitters use an actor-local 64-tick countdown. Frozen actors
// do not consume ticks. Keep identities, never stale actor addresses.
struct Emitter {
    unsigned actor;
    unsigned char ticks;
    bool cueHeld;

    unsigned pulse(bool cue) {
        const unsigned burst = cue && !cueHeld ? 10 : 0;
        cueHeld = cue;
        if (ticks && --ticks) return burst;
        ticks = 64;
        return burst + 1;
    }
};

struct SchoolAir {
    Emitter emitters[64];
    unsigned write;
    void reset() {
        for (auto& e : emitters) e.actor = ~0u;
        write = 0;
    }
    unsigned pulse(unsigned actor, bool cue) {
        for (auto& e : emitters) if (e.actor == actor) return e.pulse(cue);
        auto& e = emitters[write++ & 63];
        e = {actor,0,false};
        return e.pulse(cue);
    }
};

struct Drop {
    float x, y, radius, power;
    unsigned short phase;
    unsigned char type, life, alpha;

    void start(Random& rng, unsigned kind, float px, float py) {
        type = kind;
        x = px;
        y = py;
        alpha = 255;
        if (kind >= jetFirst) {
            // Two bubbles across the 24-unit vent, one unit beyond the lip.
            if (kind < 12) { x += rng.spread(); y += kind == 10 ? 1.f : -1.f; }
            else { x += kind == 12 ? 1.f : -1.f; y += rng.spread(); }
            radius = 4.8f;
            life = 28;
            power = .7f + .3f * rng.unit();
        } else {
            radius = kind == 1 ? 2.f : kind == 2 ? 2.8f : 4.f;
            life = 0;
            power = .2f + .8f * rng.unit();
        }
        phase = rng.next() >> 16;
    }

    void step(float wave, float upperLimit) {
        const float unit = radius * .25f;
        if (type < jetFirst) {
            phase += unsigned(800.f * power);
            x += unit * (.6f * wave) * power;
            y += .3f + 1.5f * (unit * power);
        } else {
            const float side = unit * (1.1f * wave) * power;
            phase += unsigned(2200.f * power);
            if (!life) {
                float loss = power * .25f;
                if (loss > .05f) loss = .05f;
                if (loss < .01f) loss = .01f;
                power = power > loss ? power - loss : 0.f;
            }
            const float forward = 2.7f * (unit * power);
            if (type < 12) {
                x += side * power;
                y += type == 10 ? forward : -forward;
            } else {
                x += type == 12 ? forward : -forward;
                y += side * power + 2.2f * (1.f - power);
            }
            if (life) --life;
            else alpha = alpha > 25 ? alpha - 25 : 0;
        }
        if (!alpha || y > upperLimit) type = 0;
    }

    Point size(float sine, float cosine) const {
        const float amount = power * (type < jetFirst ? .25f : .3f);
        const float scale = radius * (alpha / 255.f);
        return {scale * (1.f + amount * sine), scale * (1.f + amount * cosine)};
    }
};

struct Field {
    Drop drops[poolSize];
    Breath breath[2];
    Random rng;
    SchoolAir enemies;

    void reset() {
        for (auto& drop : drops) drop.type = 0;
        for (auto& b : breath) b = {};
        rng.state = 0;
        enemies.reset();
    }

    void emit(unsigned kind, unsigned amount, float x, float y, int player = -1) {
        if (!kind || !amount || player >= 2) return;
        const unsigned begin = player >= 0 ? unsigned(player) * breathSlots : 0;
        const unsigned end = player >= 0 ? begin + breathSlots : poolSize;
        for (unsigned i = begin; i < end; ++i) {
            if (drops[i].type) continue;
            drops[i].start(rng, kind, x, y);
            if (!--amount) break;
        }
    }

    void vent(unsigned frame, unsigned direction, bool blocked, float x, float y) {
        if (!(frame & 1) && direction < 4 && !blocked)
            emit(jetFirst + direction, 2, x, y);
    }

    template<typename Sin>
    void update(float cameraTop, float surface, Sin sine) {
        const float stop = surface - 4.f < cameraTop ? surface - 4.f : cameraTop;
        for (auto& drop : drops) {
            if (drop.type) drop.step(sine(drop.phase), stop);
        }
    }
};
} // namespace wii_sea_fx
