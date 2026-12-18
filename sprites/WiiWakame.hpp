#pragma once

namespace wii_wakame {
struct Site {
    unsigned short level;
    unsigned char area,zone;
    unsigned short x,bottom;
    unsigned char kind;
    constexpr float size() const {
        return kind==0?.5f:kind==1?.7f:kind==4?1.f:.8f;
    }
    constexpr bool visible(float cx,float cy,float width,float height) const {
        const float dx=x-cx,dy=-float(bottom)-cy;
        const float w=width*.5f+85.f*size(),h=height*.5f;
        return dx>=-w && dx<=w && dy<=h+6 && dy>=-h-176.f*size();
    }
    // 0x119e64 in USA Rev 2 d_basesNP.rel. Phase starts at the
    // corrected X coordinate, plus the current game-frame counter.
    constexpr unsigned phase(unsigned tick,unsigned age) const {
        const unsigned start=2*((x+(tick-age)%100)%100);
        return (start+(kind==3?12:1)*(age%200))%200;
    }
};

struct Mesh {
    const char* key;
    const char* path;
    unsigned bytes,slots,points,vertex,rest,track,joints,frames;
    constexpr bool valid() const {
        return slots==6 && points==253 && joints==22 && frames==100 &&
               vertex>=0x4b80 && rest>=vertex+slots*points*36 &&
               track>=rest+points*14 && bytes>=track+frames/2*joints*24;
    }
};

struct Pose {
    const Site* site;
    unsigned phase;
    void write(float* vertex,const short* rest,const short* keys,float cx,float cy) const {
        float palette[22][12];
        const short* a=keys+(phase/4)*22*12;
        const short* b=keys+((phase/4+1)%50)*22*12;
        const float t=(phase&3)*.25f;
        const float scale=site->size();
        for(unsigned i=0;i<22;++i)
            for(unsigned j=0;j<12;++j) {
                const int lo=*a++,hi=*b++;
                palette[i][j]=(lo+(hi-lo)*t)*((j&3)==3?1.f/128.f:1.f/4096.f);
            }
        for(unsigned i=0;i<253;++i,rest+=7,vertex+=9) {
            const unsigned joint=unsigned(rest[6]);
            if(joint>=22) {
                vertex[0]=vertex[1]=vertex[2]=0;
                continue;
            }
            const float* m=palette[joint];
            for(unsigned k=0;k<3;++k,m+=4) {
                vertex[k]=scale*((m[0]*rest[0]+m[1]*rest[1]+m[2]*rest[2])*(1.f/128.f)+m[3]);
                vertex[k+3]=(m[0]*rest[3]+m[1]*rest[4]+m[2]*rest[5])*(1.f/16384.f);
            }
            vertex[0]+=site->x-cx;
            vertex[1]+=-float(site->bottom)-cy;
        }
    }
};
} // namespace wii_wakame
