#pragma once

namespace wii_sign {
struct Site {
    unsigned short level;
    unsigned char area,zone;
    unsigned short x,bottom;
    unsigned char data;
    // Space below the wooden board is part of the mesh. The resource origin
    // is the foot of the post, not the centre of an arrow or a tile.
    constexpr float rootY() const {return -float(bottom);}
    constexpr unsigned pose() const {return data & 7;}
    constexpr float depth() const {return data & 16 ? -2500.f : 24.f;}
    constexpr bool visible(float cx,float cy,float width,float height) const {
        const float dx=x-cx,dy=rootY()+16-cy;
        const float w=width*.5f+24,h=height*.5f+24;
        return dx>=-w && dx<=w && dy>=-h && dy<=h;
    }
};
struct Art {const char* key;const char* path;unsigned bytes,count;};
} // namespace wii_sign
