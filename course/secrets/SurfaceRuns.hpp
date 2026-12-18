#pragma once
// Shape IDs and atlas runs used by the optional original terrain variants.
// Keep aliases identical to the cells emitted by tiles/terrain_variants.py.
namespace surface_runs {
static constexpr unsigned source(unsigned i) {
    return i >= 328 && i < 336 ? 16 + (i-328)/4 + 16*((i-328)%4) : i;
}
static constexpr bool filler(unsigned i) { return i>=18 && i<=23; }
static constexpr unsigned shape(unsigned i) {
    if (i>=2 && i<=7) return 2;
    if (filler(i)) return 18;
    if (i>=34 && i<=39) return 34;
    if (i>=328 && i<=335) return 16+(i-328)/4;
    return i;
}
static constexpr unsigned backdrop(unsigned packed) {
    const unsigned tile=packed&0x7ff;
    return (tile>>9)==1?512+shape(tile-512):tile;
}
static constexpr unsigned fade(unsigned i) {
    // A group of four alpha levels per soil cell. Skip the lift and lava samples.
    return i==18?436:i==19?336:i==20?340:i==21?344:i==22?353:304;
}
}
