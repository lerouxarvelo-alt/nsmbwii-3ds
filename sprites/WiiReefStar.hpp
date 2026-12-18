#pragma once

namespace wii_reef_star {

// Only the three static, normal Star Coins in Wii 1-4. The actor and its
// pickup sensor have distinct origins. Both offsets are in world units,
// with positive Y pointing up. No movement or water force is changed.
inline bool align(unsigned key, unsigned area, unsigned zone,
                  unsigned settings, float x, float& y, float& centerY) {
    if (key != 0x104 || area != 1 || zone != 0 || centerY != 0.f)
        return false;
    switch (settings) {
    case 0x0000: if (x != 3008.f || y != -260.f) return false; break;
    case 0x1000: if (x != 4032.f || y != -276.f) return false; break;
    case 0x2000: if (x != 4352.f || y != -448.f) return false; break;
    default: return false;
    }
    // Wii t32 uses y-19 and Gold uses y-16. The Wii then applies a -3
    // sensor offset. Both games use 12 x 15 half extents.
    y -= 3.f;
    centerY = -3.f;
    return true;
}

} // namespace wii_reef_star
