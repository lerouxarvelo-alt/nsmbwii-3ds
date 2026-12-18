#pragma once
namespace wii_flora {
struct Site {unsigned short x,y,cell;};
static constexpr bool active(unsigned key,unsigned area,unsigned zone) {
    return key==0x104 && !area && !zone;
}

// Full turn in 65536 units as on the source console. Reflection keeps the
// argument inside a single quadrant, without adding a libm dependency.
static float sine(unsigned a) {
    unsigned part=a&16383;
    if(a&16384)part=16384-part;
    const float x=part*(1.5707963267948966f/16384),q=x*x;
    float v=x*(1+q*(-1.f/6+q*(1.f/120+q*(-1.f/5040+q/362880))));
    return a&32768?-v:v;
}
static float ease(float now,float goal,float step,float limit) {
    float d=(goal-now)*step;
    if(d>limit)d=limit;
    if(d<-limit)d=-limit;
    return now+d;
}
struct Point {float x,y;};
struct Quad {
    Point bottomLeft,bottomRight,topLeft,topRight;
    static Quad upright(float x,float y,float w,float h,float skew) {
        return {{x-w*.5f,y},{x+w*.5f,y},{x-w*.5f+skew,y+h},{x+w*.5f+skew,y+h}};
    }
    static Quad turn(float x,float y,float radius,unsigned angle) {
        const float s=sine(angle)*radius,c=sine(angle+16384)*radius;
        return {{x-c+s,y-s-c},{x+c+s,y+s-c},{x-c-s,y-s+c},{x+c-s,y+s+c}};
    }
};
struct Motion {
    float sway;
    unsigned turn[2],phase[4],age;
    float pulse;
    bool back;
    void reset() {
        *this={};
        // Two fixed samples of the Wii actor's per-flower random spin
        // and per-blade phase. The host never consumes gameplay RNG.
        turn[0]=1024;
        turn[1]=10922;
        for(unsigned i=0;i<4;++i)phase[i]=1804+12786*i;
    }
    // d_basesNP.rel 0x1091d8, 0x109458 and 0x109750. The numbered
    // beat reverses the wind. A separate vocal cue expands the petals.
    void advance(bool beat,bool cue) {
        if(beat)back=!back;
        sway=ease(sway,back?-1.f:1.f,.5f,.07f);
        pulse=cue?12.5f:ease(pulse,0,.1f,1);
        for(unsigned i=0;i<2;++i) {
            const float bend=i?.565f:.505f;
            turn[i]=(turn[i]+int(500*sway*bend))&65535;
        }
        for(unsigned i=0;i<4;++i)phase[i]=(phase[i]+268+i*37)&65535;
        ++age;
    }
    void flower(const Site& p,unsigned i,Quad& stem,Quad& head) const {
        const float scale=i?.865f:.93f, bend=i?.565f:.505f;
        const unsigned tilt=unsigned(int(16000*sway*bend));
        const float x=p.x,y=-float(p.y)-2;
        const float cx=x+2.5f*sine(tilt);
        const float cy=y+10+2.5f*sine(tilt+16384);
        stem=Quad::upright(x,y,8*scale,16*scale,5*sway*bend);
        const float base=10*scale;
        const float width=pulse>base?pulse:base;
        head=Quad::turn(cx,cy,.72f*width,turn[i]);
    }
    Quad grass(const Site& p,unsigned i) const {
        // 0x109a48 advances each tuft by 400 times its motion factor.
        return Quad::upright(p.x,-float(p.y),16,16,sine(phase[i]));
    }
};
} // namespace wii_flora
