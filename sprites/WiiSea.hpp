#pragma once

// World units are pixels with +Y up. The Wii parents and the 3DS fish
// share the same four velocity indices (0.50, 0.25, 0.40, 0.15).
namespace wii_sea {

enum Kind : unsigned { Fish, Group, Urchin = 3 };
constexpr bool marked(unsigned key, unsigned data, Kind kind) {
    return key == 0x104 && (data >> 22) == (0x164u + kind);
}

// This bit is private to the converted Urchin record. It survives its
// animation updates, and is cleared on the next capture.
constexpr unsigned settled = 1u << 21;
template<class Actor>
inline bool grounded(const Actor* a) {
    return a && marked(0x104, a->spriteData2, Urchin) &&
           (a->spriteData2 & settled) && a->doExecute;
}

struct Offset { signed char x, y; };
inline Offset offset(unsigned family, unsigned variant, unsigned child) {
    // Signed center offsets of the four children of daEnPukuPukuParent.
    // The direction changes swimming velocity, never the arrangement.
    static constexpr signed char layout[3][2][4][4] = {
        {
            {{16,16,36,38},{16,32,28,48},{16,32,48,64},{16,32,48,64}},
            {{-8,-36,-11,-40},{-36,-8,-64,-32},{-8,-36,-4,-39},{-36,-8,-40,-12}}
        },{
            {{8,36,64,92},{8,36,64,92},{8,36,64,92},{8,36,64,92}},
            {{-8,-16,-4,-20},{-20,-8,-18,-3},{-18,-4,-8,-20},{-5,-20,-18,-8}}
        },{
            {{8,16,24,13},{8,24,5,20},{20,13,8,24},{8,28,24,4}},
            {{-8,-36,-64,-92},{-8,-36,-64,-92},{-8,-36,-64,-92},{-8,-36,-64,-92}}
        }
    };
    const auto& row = layout[family < 3 ? family : 0];
    return {row[0][variant & 3][child & 3], row[1][variant & 3][child & 3]};
}

struct Child {
    Offset center;
    unsigned char speed;
    bool large;
};

struct School {
    // All four native records share one spawn position, profile and
    // activation window. A repeated child starts a fresh activation.
    unsigned char seen, variant, large;
    template<class Rand>
    Child next(unsigned data, Rand roll) {
        const unsigned child = (data >> 16) & 3;
        const unsigned bit = 1u << child;
        if (!seen || (seen & bit)) {
            seen = 0;
            variant = (data >> 8) & 15;
            if (!variant) variant = roll(4);
            const unsigned count = (data >> 12) & 15;
            large = count >= 4 ? 15 : 0;
            // The original permits eight attempts, including collisions.
            if (count < 4)
                for (unsigned tries = 0, used = 0; tries < 8 && used < count; ++tries) {
                    unsigned draw = 1u << roll(4);
                    if (!(large & draw)) ++used;
                    large |= draw;
                }
        }
        seen |= bit;
        static constexpr unsigned char speed[] = {0, 2, 1, 3};
        return {offset(data & 15, variant, child),
                speed[((data >> 3) & 2) + roll(2)], (large & bit) != 0};
    }
};

// Wii Unizoo uses distance from the nearer end of the path, even on
// departure. Gold uses only distance to the target. Low and high are the
// original authored endpoints, independent of impacts and ice drift.
inline float advance(float at, float low, float high, unsigned& towardsLow) {
    const float gap = (at > (low + high) * .5f) ? high - at : at - low;
    float step = gap * .0625f + .125f;
    if (step > .5f) step = .5f;
    if (step < .125f) step = .125f;
    float next = towardsLow ? at - step : at + step;
    if (next >= high) { towardsLow = 1; return high; }
    if (next <= low) { towardsLow = 0; return low; }
    return next;
}
} // namespace wii_sea
