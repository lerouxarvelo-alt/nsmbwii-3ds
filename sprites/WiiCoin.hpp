#pragma once
// Portable motion and pickup rules for the Wii coin actors. Angles in this
// file are signed/unsigned 16-bit turns, positive to the left at the top.
namespace wii_coins {
struct Room {
    unsigned short key, area, zone;
    unsigned short first, count, hill, nHills, ring, nRings, blue, nBlue, bolt, nBolts;
    unsigned short bpm, quota;
};
struct Coin {
    unsigned short x,y;
    unsigned char mode,owner;
};
struct Hill {
    unsigned short x,y;
    unsigned settings;
    unsigned char layer;
    unsigned type() const {return (settings>>20)&7;}
    unsigned tiles() const {
        static constexpr unsigned char size[]={0,9,16,25,32,5,7,10};
        return type() ? size[type()] : 1+((settings>>8)&255);
    }
    float radius() const {return 16.f*tiles();}
    float centerY() const {return -float(y)-radius();}
    int speed() const {
        // Preserve the truncation and float operation order of Wii
        // d_basesNP.rel 0x816cc..0x81724, including custom radii.
        const float k=10.f*(1.f/tiles());
        int d=int(k*(32.f*(1+((settings>>4)&15))));
        return settings&1 ? -d : d;
    }
    unsigned angle(unsigned ticks) const {return (ticks*unsigned(speed()))&0xffff;}
};
struct Ring {
    unsigned char parent,distance,angle;
};
struct Blue {unsigned short x,y;};
struct Bolt {
    unsigned short x,y;
    unsigned settings;
    bool driver;
};
struct Offset {short x,y;};
struct Point {float x,y;};

inline float sine(unsigned turn) {
    unsigned part=turn&0x3fff;
    if(turn&0x4000)part=0x4000-part;
    const float a=part*(1.5707963267948966f/16384);
    const float x=a*a;
    const float p=a*(1+x*(-1.f/6+x*(1.f/120+x*(-1.f/5040+
                          x*(1.f/362880-x/39916800.f)))));
    return turn&0x8000 ? -p : p;
}
inline Point orbit(const Hill& hill, const Ring& ring, unsigned turn) {
    const unsigned theta=turn-(ring.angle<<8);
    const float r=hill.radius()+8.f+16.f*ring.distance;
    return {hill.x-r*sine(theta),hill.centerY()+r*sine(theta+0x4000)};
}

// Both conductor actors switch clips on every tick of the music clock.
// Each CHR0 track spans 60 frames. The translated bone is relative to the
// usual coin center. One reversed track plays in the opposite direction.
struct Dance {
    unsigned beat, elapsed;
    bool started;
    // The Wii controller (d_basesNP 0x50450) advances only on music
    // markers. Its 60-frame tracks may switch once less than ten animation
    // frames remain (0x4f6bc). An early pulse must not cut the pose short.
    void tick(unsigned bpm, bool marker) {
        if(started) {
            elapsed+=bpm;
            if(elapsed>3600)elapsed=3600;
        }
        if(!marker || (started && elapsed<=3000))return;
        if(started)++beat;
        started=true;
        elapsed=0;
    }
    Point at(const Offset* steps, bool reverse) const {
        const unsigned base=(((beat&1)!=0)^reverse) ? 241 : 0;
        const float k=elapsed*(240.f/3600);
        const unsigned i=unsigned(k)<240 ? unsigned(k) : 239;
        const float t=k-i;
        const auto& a=steps[base+i];
        const auto& b=steps[base+i+1];
        return {(a.x+t*(b.x-a.x))*(1.f/512),(a.y+t*(b.y-a.y))*(1.f/512)};
    }
};

struct Collected {
    unsigned words[4];
    bool test(unsigned n) const {return n<128 && ((words[n>>5]>>(n&31))&1);}
    bool set(unsigned n) {
        if(n>=128 || test(n))return false;
        words[n>>5]|=1u<<(n&31);
        return true;
    }
};
struct Applause {
    Collected coins,blue;
    unsigned normalCount,blueCount;
    bool normal(const Coin* group,unsigned count,float x,float y) {
        for(unsigned n=0;n<count;++n) {
            const float dx=group[n].x-x, dy=group[n].y+y;
            if(group[n].mode==8 && dx>=-8 && dx<8 && dy>=-8 && dy<8 && coins.set(n)) {
                ++normalCount;
                return true;
            }
        }
        return false;
    }
    bool switched(const Blue* group,unsigned count,int x,int y) {
        for(unsigned n=0;n<count;++n) {
            if(group[n].x==x && group[n].y==y && blue.set(n)) {
                ++blueCount;
                return true;
            }
        }
        return false;
    }
    bool complete(const Room& r) const {
        return (r.quota || r.nBlue) && normalCount==r.quota && blueCount==r.nBlue;
    }
};
}
