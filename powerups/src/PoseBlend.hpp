#pragma once

// Blend rigid transforms in joint space. Interpolating matrix entries
// directly collapses limbs at large angles such as the pipe-to-swim turn.
namespace poses {
struct Rotation {
    float x,y,z,w;
    float dot(const Rotation& r) const {return x*r.x+y*r.y+z*r.z+w*r.w;}
    Rotation unit() const {
        float q=dot(*this);
        if(!(q>.000001f && q<256.f))return {0,0,0,1};
        float length;
#ifdef __arm__
        asm("vsqrt.f32 %0,%1" : "=t"(length) : "t"(q));
#else
        length=__builtin_sqrtf(q);
#endif
        float scale=1.f/length;
        return {x*scale,y*scale,z*scale,w*scale};
    }
    template<class Matrix>
    static Rotation read(const Matrix& m) {
        const auto& a=m.rows;
        float xx=a[0][0],yy=a[1][1],zz=a[2][2];
        float xy=a[0][1]+a[1][0],xz=a[0][2]+a[2][0],yz=a[1][2]+a[2][1];
        float xw=a[2][1]-a[1][2],yw=a[0][2]-a[2][0],zw=a[1][0]-a[0][1];
        if(xx+yy+zz>0)return Rotation{xw,yw,zw,1+xx+yy+zz}.unit();
        if(xx>yy && xx>zz)return Rotation{1+xx-yy-zz,xy,xz,xw}.unit();
        if(yy>zz)return Rotation{xy,1+yy-xx-zz,yz,yw}.unit();
        return Rotation{xz,yz,1+zz-xx-yy,zw}.unit();
    }
    Rotation mix(const Rotation& b,float t) const {
        float h=1-t,k=dot(b)<0?-t:t;
        return Rotation{x*h+b.x*k,y*h+b.y*k,z*h+b.z*k,w*h+b.w*k}.unit();
    }
    template<class Matrix>
    void write(Matrix& m) const {
        auto& a=m.rows;
        a[0][0]=1-2*(y*y+z*z); a[0][1]=2*(x*y-z*w); a[0][2]=2*(x*z+y*w);
        a[1][0]=2*(x*y+z*w); a[1][1]=1-2*(x*x+z*z); a[1][2]=2*(y*z-x*w);
        a[2][0]=2*(x*z-y*w); a[2][1]=2*(y*z+x*w); a[2][2]=1-2*(x*x+y*y);
    }
};

struct Joint {
    Rotation rot;
    float x,y,z;
    template<class Matrix>
    void sample(const Matrix& mat) {
        rot=Rotation::read(mat);
        x=mat.rows[0][3];y=mat.rows[1][3];z=mat.rows[2][3];
    }
    template<class Matrix>
    void toward(const Joint& from,Matrix& mat,float t) {
        rot=from.rot.mix(rot,t);
        rot.write(mat);
        x=mat.rows[0][3]=from.x+(x-from.x)*t;
        y=mat.rows[1][3]=from.y+(y-from.y)*t;
        z=mat.rows[2][3]=from.z+(z-from.z)*t;
    }
};
enum State : unsigned {
    Native, Pipe, Idle, Travel, TurnBack, Jump, Crouch, Slide, SlideAir,
    Swimmer, Stroke, Shot, WaterShot, Ready, Rotate, Fly, DiveDown, TouchDown,
    Lift, Hold, WalkBlock, Throw, ActEnd, Climb, Door, Low, Shell, Hips,
    Clear, Stamping, SwimPipe
};
// The Wii helmet is taller than the native player's pipe clearance.
// During a downward exit, lead the scripted descent with the visible rig.
// Fade the lead as the fall/swim takes over. Never move the collision box.
struct PipeClearance {
    float startY,drop;
    unsigned release;
    bool inside,leaving;
    void step(bool propeller,bool pipe,bool demo,bool airborne,float y,bool luigi) {
        if(!propeller) {*this={};return;}
        if(pipe) {inside=true;leaving=false;drop=0;release=0;return;}
        if(inside) {inside=false;leaving=true;startY=y;}
        if(!leaving)return;
        if(demo) {
            float d=(startY-y)/18.f;
            d=d<0?0:d>1?1:d;
            drop=(luigi?10.5f:7.5f)*d*d*(3-2*d);
            return;
        }
        if(!airborne || drop<=0 || ++release>=26) {*this={};return;}
    }
    float offset() const {
        float t=release>5?(release-5)/21.f:0.f;
        return drop*(1-t*t*(3-2*t));
    }
};
// Angles counter the downward sweep of swim_fire_at2. Aim forward
// through the release, then give pitch back to the current swim direction.
inline int castPitch(float time,int tilt) {
    static constexpr unsigned char arc[]={0,12,22,31,38,44,49,52,54,54,54,53,51,48,44,39,32,23,12,0};
    if(!(time>0 && time<19))return tilt;
    int i=int(time);
    float degrees=arc[i]+(time-i)*(int(arc[i+1])-arc[i]);
    return int(degrees*(65536.f/360.f)+tilt*(1.f-degrees/56.f));
}
struct Mixer {
    struct Bones { Joint part[15]; float scale[6][3]; };
    Bones last,origin;
    unsigned stamp,start,length;
    State current;
    const void* rig;
    const void* body;
    unsigned valid;
    // Transform the tip of the left flipper through the blended wrist,
    // forearm, shoulder, spine and root using the costume's bone lengths.
    // Each link inherits only its direct parent's segment scale.
    struct Point { float x,y,z; };
    bool flipper(const void* r,unsigned now,Point& tip) const {
        constexpr unsigned bones=(1<<10)|(1<<9)|(1<<8)|(1<<7)|1;
        if(r!=rig || now-stamp>1 || current!=WaterShot || (valid&bones)!=bones)return false;
        Point v={3.f*last.scale[2][0],0,0};
        const int chain[]={10,9,8,7,0};
        for(int j:chain) {
            const auto& joint=last.part[j];
            const auto& q=joint.rot;
            const float* s=j>8?last.scale[j-9]:nullptr;
            // q v q^-1 in vector form.
            float a=2*(q.y*v.z-q.z*v.y),b=2*(q.z*v.x-q.x*v.z),c=2*(q.x*v.y-q.y*v.x);
            v={v.x+q.w*a+q.y*c-q.z*b+joint.x*(s?s[0]:1.f),
               v.y+q.w*b+q.z*a-q.x*c+joint.y*(s?s[1]:1.f),
               v.z+q.w*c+q.x*b-q.y*a+joint.z*(s?s[2]:1.f)};
        }
        if(!(v.z>0 && v.z<32 && v.y>-15 && v.y<40))return false;
        tip=v;
        return true;
    }
    void clear() {valid=0;length=0;current=Native;rig=nullptr;body=nullptr;}
    static bool wet(State s) {return s==Swimmer || s==Stroke || s==WaterShot || s==SwimPipe;}
    static unsigned time(State a,State b) {
        if(a==b)return 0;
        if(b==Clear)return 3;
        if(b==Low)return 2;
        if(a==Pipe || b==Pipe || a==SwimPipe || b==SwimPipe)
            return wet(a)||wet(b)?10:4;
        if(a==Rotate || a==Fly || b==Rotate || b==Fly || b==DiveDown || b==TouchDown)return 2;
        if(b==WaterShot && (a==Swimmer || a==Stroke))return 5;
        if(a==Lift || b==Lift || b==Throw || b==Shot || b==WaterShot)return 3;
        if(a==Slide || b==Slide || a==SlideAir || b==SlideAir)
            return (a==SlideAir || b==SlideAir)?2:5;
        if(wet(a)!=wet(b))return 8;
        if(b==Stroke || a==Stroke)return 3;
        if(b==Crouch || b==Jump || b==TurnBack || b==Hips)return 3;
        return 5;
    }
    void recast(unsigned frame) {
        if(!valid || (current!=Shot && current!=WaterShot) || frame-stamp>2)return;
        origin=last;
        start=frame;
        length=3;
    }
    float phase(unsigned frame,State next,const void* r,const void* b) {
        if(r!=rig || b!=body || frame-stamp>2 || !valid) {
            clear(); rig=r;body=b;
        }
        if(valid && next!=current) {
            // Freeze the last *visible* pose, including an interrupted
            // blend. Repeated evaluations in one render use one timestamp.
            for(unsigned i=0;i<15;i++)origin.part[i]=last.part[i];
            for(int i=0;i<6;i++)for(int j=0;j<3;j++)origin.scale[i][j]=last.scale[i][j];
            start=frame;
            length=time(current,next);
        }
        current=next; stamp=frame;
        unsigned tick=frame-start+1;
        if(tick>=length) {length=0;return 1;}
        float t=float(tick)/float(length);
        return t*t*(3-2*t);
    }
};
}
