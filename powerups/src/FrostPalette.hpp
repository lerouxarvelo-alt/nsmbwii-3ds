#pragma once
#include "sys/ResourceMgr.h"

namespace frost {
// The Gold player model already has normal and Fire textures. Compare the
// two ETC1 palettes to distinguish the shirt and cap from white gloves.
// Edit only the live linear copy. The original stays in the resource.
inline bool fabric(const u8* base,const u8* fire) {
    const int red=base[7],green=base[6],blue=base[5];
    return (red>green+45 && red>blue+45) &&
           fire[6]>green+28 && fire[5]>blue+28;
}
inline u8 channel(int lum,int shift,int maxval) {
    int c=lum+shift;
    return c<0 ? 0 : c>maxval ? maxval : c;
}
inline void apply(const u8* buf,const u8* fire,u8* v) {
    const auto* file=reinterpret_cast<const u32*>(buf);
    const auto* tx=reinterpret_cast<const u32*>(buf+0xd938);
    if(tx[1]!=0x424f5854 || tx[13]!=12 || tx[17]!=0x2a80 || tx[21] ||
       file[0xd924/4]>file[3]-0xd924-8192 || !dynamicgfx::linear(v,10880))return;
    const auto* normal=buf+0xd924+file[0xd924/4];
    int start=0;
    for(int mip=0;mip<4;++mip) {
        int side=32>>mip;
        for(int q=0;q<side*side;++q) {
            const int tile=q/4;
            const int x=((tile%(side/2))*2+(q&1))<<mip;
            const int y=((tile/(side/2))*2+((q>>1)&1))<<mip;
            int hits=0;
            for(int row=y;row<y+(1<<mip);++row)
                for(int col=x;col<x+(1<<mip);++col) {
                    int i=8*(4*(row/2*16+col/2)+2*(row&1)+(col&1));
                    hits+=fabric(normal+i,fire+i);
                }
            if(hits*2<(1<<(2*mip))) continue;
            int j=start+q*8;
            if(fire[j+4]&2) {
                // Differential mode. Retain the signed second subblock delta.
                int lum=fire[j+6]>>3;
                v[j+7]=(channel(lum,-20,27)<<3)|(fire[j+7]&7);
                v[j+6]=(channel(lum,-4,27)<<3)|(fire[j+6]&7);
                v[j+5]=(channel(lum,3,28)<<3)|(fire[j+5]&7);
            } else {
                int a=fire[j+6]>>4,b=fire[j+6]&15;
                v[j+7]=(channel(a,-10,15)<<4)|channel(b,-10,15);
                v[j+6]=(channel(a,-2,15)<<4)|channel(b,-2,15);
                v[j+5]=(channel(a,2,15)<<4)|channel(b,2,15);
            }
        }
        start+=side*side*8;
    }
}
}
