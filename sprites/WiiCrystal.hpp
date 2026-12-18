#pragma once

// t96 stores a 16-bit phase, while Gold stores a full 32-bit turn.
// The earliest recorded source pose is neutral, before the first step.
namespace wii_crystals {
struct Mesh {
    const char *key,*path;
    unsigned bytes;
    unsigned short end[4];
    unsigned vertices() const {return end[3];}
};
struct Site {
    unsigned short pivotX,pivotY,centerX,centerY,halfWidth,halfHeight;
    unsigned char model;
    unsigned settings;
    int step() const {
        int d=(settings>>20 & 15)*32;
        return settings&4096 ? -d : d;
    }
    unsigned dwell() const {return (settings>>16 & 15)*16;}
    unsigned amplitude() const {return (settings>>28)*2048;}
};

struct Block {
    unsigned short site,x,y;
    bool matches(const Site& pivot,float c,float s,float px,float py) const {
        const float dx=float(x)-pivot.pivotX,dy=float(pivot.pivotY)-y;
        const float ex=px-(pivot.pivotX+c*dx-s*dy);
        const float ey=py-(-float(pivot.pivotY)+s*dx+c*dy);
        // The collision hook can run on the preceding render sample.
        return ex*ex+ey*ey<9.f;
    }
};

struct Phase {
    unsigned pending,visible;
    bool valid;
    // Gold evaluates after adding the step. Wii uses the previous sample
    // and holds it at each crossing. Quantize at the same point as Wii.
    unsigned publish(unsigned result,bool dwelling) {
        if(!valid){valid=true;visible=pending=0xc0000000u;}
        if(!dwelling) {
            visible=pending;
            pending=result & 0xffff0000u;
        }
        return visible;
    }
    int turn() const {
        return valid ? int(visible>>16)-0xc000 : 0;
    }
};

struct Pose {
    float c,s,x,y;
    // All real rotations in this course lie in [-pi/16, pi/16].
    void set(const Site& site,int turn) {
        const float a=turn*(3.14159265359f/32768.f);
        const float k=a*a;
        c=1+k*(-.5f+k*(1.f/24-k/720));
        s=a*(1+k*(-1.f/6+k*(1.f/120-k/5040)));
        const float dx=float(site.centerX)-site.pivotX;
        const float dy=float(site.pivotY)-site.centerY;
        x=site.pivotX+c*dx-s*dy;
        y=-float(site.pivotY)+s*dx+c*dy;
    }

    bool contains(const Site& site,float px,float py,float& depth) const {
        float dx=px-x,dy=py-y;
        float side=c*dx+s*dy;
        depth=site.halfHeight+s*dx-c*dy;
        return side>=-site.halfWidth && side<=site.halfWidth &&
               depth>=0 && depth<=2*site.halfHeight;
    }

    // A frozen block stays upright. Contact occurs under the leading foot
    // on the uphill side. Clamp the sample to the shared part of the spans.
    bool top(const Site& site,float px,float radius,float& py,float& along) const {
        float mid=x-s*site.halfHeight;
        float extent=site.halfWidth*c;
        if(px+radius<mid-extent || px-radius>mid+extent)return false;
        float touch=px+(s>0?radius:-radius);
        if(touch>mid+extent)touch=mid+extent;
        if(touch<mid-extent)touch=mid-extent;
        along=(touch-mid)/c;
        py=y+s*along+c*site.halfHeight;
        return true;
    }
};

struct Landing {
    float x,y;
    bool found;

    void test(const Site& site,const Pose& previous,const Pose& now,
              float px,float py,float radius,float slide,float dy,bool fresh) {
        float oldTop,along;
        if(!previous.top(site,px-slide,radius,oldTop,along))return;
        float prior=py-oldTop;
        float tolerance=fresh?4.25f:1.25f;
        bool riding=prior>=-tolerance && prior<=tolerance;
        if(!riding && prior<0)return;
        float carry=(now.x-previous.x)+(now.c-previous.c)*along
                    -(now.s-previous.s)*site.halfHeight;
        float nx=px+(riding?carry:0);
        float top;
        if(!now.top(site,nx,radius,top,along))return;
        if(!riding && py+dy>top)return;
        if(found && y>=top)return;
        x=nx;
        y=top;
        found=true;
    }
};

// UV origins wrap in GX. Interpolate the original RGB texels in their
// square, power-of-two environment map with eight bits of precision.
template<unsigned N>
inline void shade(const unsigned char (*table)[3],float u,float v,
                  const unsigned char* gain,unsigned char* dst) {
    const unsigned x=unsigned((u+4.f)*float(N*256)-128.f);
    const unsigned y=unsigned((v+4.f)*float(N*256)-128.f);
    const unsigned x0=(x>>8)&(N-1),x1=(x0+1)&(N-1);
    const unsigned y0=((y>>8)&(N-1))*N,y1=(y0+N)&(N*N-1);
    const unsigned l=x&255,t=y&255;
    for(unsigned i=0;i<3;++i) {
        unsigned a=table[x0+y0][i]*(256-l)+table[x1+y0][i]*l;
        unsigned b=table[x0+y1][i]*(256-l)+table[x1+y1][i]*l;
        unsigned value=(a*(256-t)+b*t+32768)>>16;
        dst[i]=static_cast<unsigned char>((value*gain[i]+127)/255);
    }
    dst[3]=255;
}
} // namespace wii_crystals
