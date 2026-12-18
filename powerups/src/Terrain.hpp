#pragma once
#include "IceCore.hpp"

namespace ice {
// USA Gold terrain uses 16-pixel cells with a downward Y axis. For a
// ceiling, flip the height in the tile, then use the same profile table.
inline Tile sampleTile(unsigned long long bits,float x,float depth) {
    const unsigned type=bits&255;
    const unsigned mask=(bits>>32)&255;
    if((type==11 || type==12) && mask) {
        const unsigned v=(bits>>16)&255;
        float u=x-float(unsigned(x)&~15u);
        float h=16-(depth-float(unsigned(depth)&~15u));
        if(type==12)h=16-h;
        float limit=16;
        if(v<=1) limit=v==0?u:16-u;
        else if(v<=5) {
            float d=16*((v-2)&1)+u;
            limit=v<4?d*.5f:16-d*.5f;
        } else if(v<10) {
            float d=(v<8?u:16-u)*2;
            limit=d-16*float(v==7 || v==8);
        } else if(v>=11 && v<35) {
            unsigned n=v<19?4:8;
            unsigned seg=v-(n==4?11:19);
            float d=(16*(seg&(n-1))+u)/float(n);
            limit=seg<n?d:16-d;
        }
        if(h>limit)return Tile::Air;
    }
    switch(mask) {
        case 1:case 0x11:case 0x12:return Tile::Solid;
        case 2:case 0x21:case 0x22:return Tile::Platform;
        case 3:return Tile::Underside;
        case 4:return Tile::Slab;
        default:return Tile::Air;
    }
}
}
