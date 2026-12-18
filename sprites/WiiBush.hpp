#pragma once

namespace wii_bush {
struct Art {
    const char* key;
    const char* path;
    unsigned bytes,count;
    float x,y,z;
};
struct Band { unsigned char first,limit,radius; };
struct Turn { short c,s; };
struct Site {
    unsigned short level;
    unsigned char area,zone;
    unsigned short x,bottom;
    unsigned char type;
    constexpr bool visible(float cx,float cy,float width,float height,unsigned radius) const {
        // The bush root is buried in the turf. Keep both moving leaf groups
        // alive until the taller of them has scrolled fully out of view.
        const float dx=x-cx,dy=-float(bottom)+radius-cy;
        const float w=width*.5f+radius,h=height*.5f+radius+10.f;
        return dx>=-w && dx<=w && dy>=-h && dy<=h;
    }
};
} // namespace wii_bush
