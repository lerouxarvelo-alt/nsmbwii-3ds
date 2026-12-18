#pragma once
// Geometry and motion for Wii t355 and t360. No graphics or game headers
// are needed for the course and collision tests.
namespace wii_burrow {
struct Art {const char* key;const char* path;unsigned bytes,vertices;};
struct Vec {float x,y;};
struct Rotation {
    float s,c;
    static float sine(unsigned turn) {
        unsigned phase=turn&16383;
        if(turn&16384)phase=16384-phase;
        const float a=phase*(1.5707963267948966f/16384),q=a*a;
        const float k=a*(1+q*(-1.f/6+q*(1.f/120+q*(-1.f/5040+
                            q*(1.f/362880-q/39916800.f)))));
        return turn&32768?-k:k;
    }
    explicit Rotation(unsigned turn):s(sine(turn)),c(sine(turn+16384)){}
    Vec forward(float x,float y) const {return {c*x-s*y,s*x+c*y};}
    Vec local(float x,float y) const {return {c*x+s*y,c*y-s*x};}
};
struct Site {
    unsigned short key;
    unsigned char area,zone;
    unsigned short x,depth;
    unsigned settings;
    unsigned char model,layer,event;
    unsigned holes()const {return model==1?8:1;}
    unsigned entry()const {return (settings>>8)&15;}
    unsigned start()const {return (0u-((settings>>12)&0xf000u))&0xffffu;}
    int speed()const {
        // Truncation happens before the sign is applied on Wii.
        int step=int((10.f/25)*(32.f*(1+((settings>>4)&15))));
        return settings&1 ? -step : step;
    }
    unsigned angle(unsigned age)const {return (start()+age*unsigned(speed()))&65535;}
    unsigned phase(unsigned turn,unsigned i) const {return (turn+8192*i)&65535;}
    Vec mouth(unsigned turn,unsigned i)const {
        auto v=Rotation(phase(turn,i)).forward(0,352);
        return {x+v.x,v.y-depth};
    }
    int lip(unsigned turn,float px,float py)const {
        for(unsigned i=0;i<holes();++i) {
            const Rotation r(phase(turn,i));
            if(r.c<.5f)continue;
            const auto v=r.local(px-x,py+depth);
            if(v.x>=-12 && v.x<=12 && v.y>=348 && v.y<359)return int(i);
        }
        return -1;
    }
    // Pieces of the rotating grass rim, walls and pipe lip in clockwise
    // order, around one shared pivot. Gold's moving-surface solver uses
    // the previous rim too, so there are no separate, drifting walls.
    static constexpr unsigned maxSides=120;
    template<class Emit>
    unsigned outline(Emit write)const {
        unsigned n=0;
        const unsigned sides=holes()==8?10:110;
        const unsigned stride=65536/holes();
        for(unsigned h=0;h<holes();++h) {
            Rotation r(0u-h*stride);
            auto point=[&](float a,float b){write(n++,r.forward(a,b));};
            // Wii's lip is at -48 and both shoulders at -2 below the
            // crest. The visible shaft is 32 units wide. The shoulders
            // join the round part of the rim at +/-32.
            point(-32,398.72f);
            point(-16,398);
            point(-16,352);
            point(16,352);
            point(16,398);
            point(32,398.72f);
            for(unsigned k=1;k<sides;++k) {
                unsigned t=836+((stride-1672)*k+sides/2)/sides;
                write(n++,Rotation(0u-h*stride-t).forward(0,400));
            }
        }
        return n;
    }
};
} // namespace wii_burrow
