#pragma once
// The camera covers at most 400x240 map units. An 8x8-tile margin keeps the
// texture anchored in the map as the view pans and zooms.
namespace ripples {
struct Meta {
    unsigned magic,version,region,width,height,stride,pad[2];
    bool check(int w,int mapW,int mapH,unsigned size)const{
        if(magic!=0x464c5754||version!=1||region!=unsigned(w)||w<1||w>9)return false;
        if(mapW<400||mapH<240||mapW>1024||mapH>1024||((mapW|mapH)&15))return false;
        return stride==4&&!pad[0]&&!pad[1]&&width*2==unsigned(mapW)&&height*2==unsigned(mapH)
            &&width<=512&&height<=512&&width*height<=131072&&size==sizeof(Meta)+4*width*height;
    }
};
struct Light {u8 material,level,a,b;};
static_assert(sizeof(Light)==4&&sizeof(Meta)==32,"Invalid map format");
static constexpr u8 sine[256]={
    128,131,134,137,140,143,146,149,152,155,158,162,165,167,170,173,176,179,182,185,188,190,193,196,198,201,203,206,208,211,213,215,
    218,220,222,224,226,228,230,232,234,235,237,238,240,241,243,244,245,246,248,249,250,250,251,252,253,253,254,254,254,255,255,255,
    255,255,255,255,254,254,254,253,253,252,251,250,250,249,248,246,245,244,243,241,240,238,237,235,234,232,230,228,226,224,222,220,
    218,215,213,211,208,206,203,201,198,196,193,190,188,185,182,179,176,173,170,167,165,162,158,155,152,149,146,143,140,137,134,131,
    128,124,121,118,115,112,109,106,103,100,97,93,90,88,85,82,79,76,73,70,67,65,62,59,57,54,52,49,47,44,42,40,
    37,35,33,31,29,27,25,23,21,20,18,17,15,14,12,11,10,9,7,6,5,5,4,3,2,2,1,1,1,0,0,0,
    0,0,0,0,1,1,1,2,2,3,4,5,5,6,7,9,10,11,12,14,15,17,18,20,21,23,25,27,29,31,33,35,
    37,40,42,44,47,49,52,54,57,59,62,65,67,70,73,76,79,82,85,88,90,93,97,100,103,106,109,112,115,118,121,124,
};
inline u16 tint(const Light& cell,unsigned t){
    if(!cell.material)return 0;
    int a=sine[u8(cell.a+t)],b=sine[u8(cell.b-2*t)];
    int glow=a+b;
    unsigned ink=0,opacity=0;
    switch(cell.material){
        case 1: // surf, soft trough and a short sharp crest
            if(glow>413){ink=0xdfff;opacity=3+((glow-414)>>4);}
            else if(glow<125){ink=0x1490;opacity=1+((125-glow)>>5);}
            else if(glow>314){ink=0x6ff0;opacity=1+((glow-315)>>6);}
            break;
        case 2: // tree crowns
            if(glow>344){ink=0xefd0;opacity=1+((glow-345)>>6);}
            else if(glow<119){ink=0x1740;opacity=1+((119-glow)>>6);}
            break;
        case 3: // clouds
            if(a>b+64){ink=0xcff0;opacity=1+((a-b-65)>>6);}
            else if(glow<128){ink=0x69d0;opacity=1+((128-glow)>>6);}
            break;
        case 4: // lava
            if(glow>268){ink=0xfd30;opacity=1+((glow-269)>>5);}
            else if(glow<204){ink=0x9200;opacity=1+((204-glow)>>5);}
            break;
        case 5: // distant mountains and sky
            if(glow>388){ink=0xfff0;opacity=1+((glow-389)>>6);}
            else if(glow<96){ink=0x4890;opacity=1;}
            break;
        default:return 0;
    }
    if(!opacity)return 0;
    int coverage=(opacity*cell.level+127)>>8;
    return coverage?u16((ink&0xfff0)|coverage):0;
}
inline unsigned swizzle(unsigned value){
    return (value&1)|((value&2)<<1)|((value&4)<<2);
}
inline unsigned offset(unsigned x,unsigned y){
    return (y/8*32+x/8)*64+swizzle(x)+2*swizzle(y);
}
struct Window {
    int left,top;
    unsigned tick;
    bool ready;
    void reset(){ready=false;}
    static int snap(int x){return x<0?0:x&~15;}
    bool dirty(int x,int y,unsigned now)const{
        return !ready||left!=snap(x)||top!=snap(y)||now-tick>=4;
    }
    void cast(u16* dst,const Light* src,const Meta& m,int x,int y,unsigned now){
        left=snap(x);top=snap(y);tick=now;ready=true;
        unsigned sx=unsigned(left)/2,sy=unsigned(top)/2;
        unsigned phase=now*(m.region==8?2:1);
        // Fill whole tiles. The inner loop writes one aligned texture tile
        // and reads eight adjacent map samples, including transparent cells.
        for(unsigned ty=0;ty<128;ty+=8)
        for(unsigned tx=0;tx<256;tx+=8){
            if(sx+tx>=m.width||sy+ty>=m.height){
                for(unsigned k=0;k<64;++k)dst[k]=0;
            }else{
                for(unsigned v=0;v<8;++v){
                    const auto* row=src+(sy+ty+v)*m.width+sx+tx;
                    auto* out=dst+2*swizzle(v);
                    for(unsigned u=0;u<8;++u)out[swizzle(u)]=tint(row[u],phase);
                }
            }
            dst+=64;
        }
    }
};
}
