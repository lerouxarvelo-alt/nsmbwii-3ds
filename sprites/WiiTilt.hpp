#pragma once
// Single-player control of the Wii soroban platform. Node 0 is the exact
// initial point, followed by the ordered route from one stop to the other.
// Controls are latched at rest. The player can release the pad immediately.
namespace wii_tilt {
constexpr unsigned idle=0x378, on=0x379;
constexpr unsigned ownershipDelay=16;
struct Travel {
    unsigned char at,toward;
    signed char heading,lastStop;
    bool ready,started,stopped;
    float x,y,velocity,acceleration;
    template<class Node>
    bool enter(const Node* path,unsigned count) {
        if(!path || count<3 || count>32)return false;
        for(unsigned i=1;i<count;++i) {
            if(path[0].x!=path[i].x || path[0].y!=path[i].y)continue;
            x=path[i].x;y=path[i].y;
            at=toward=i;ready=true;
            heading=lastStop=0;velocity=acceleration=0;
            return true;
        }
        return false;
    }
    static float distance(float d2) {
#if defined(__arm__) && defined(__VFP_FP__)
        float length;
        asm("vsqrt.f32 %0, %1":"=t"(length):"t"(d2));
        return length;
#else
        return __builtin_sqrtf(d2);
#endif
    }
    template<class Node>
    bool nearStop(const Node* path,unsigned count,float px,float py) const {
        // The stop occupies half an end tile on the approach side.
        // The outer Wii probes sit 24 pixels either side of the centre.
        // Vertical travel probes use the centre and a 0.1 pixel tolerance.
        const unsigned end=heading>0?count-1:1;
        const auto& stop=path[end];
        const auto& prior=path[heading>0?end-1:end+1];
        if(prior.y==stop.y)
            return (stop.x>prior.x?stop.x-px:px-stop.x)<=32.1f;
        if(prior.x==stop.x)
            return (stop.y>prior.y?stop.y-py:py-stop.y)<=8.1f;
        return false;
    }
    template<class Node>
    bool tick(const Node* path,unsigned count,int input) {
        started=stopped=false;
        if(!ready && !enter(path,count))return false;
        if(!path || count<3 || count>32 || at>=count || toward>=count)return false;
        if(!heading) {
            if(!input || input==lastStop)return true;
            heading=input>0?1:-1;
            started=true;
            if(at!=toward && (toward>at)!=(heading>0)) {
                auto n=at;at=toward;toward=n;
            }
            // One state transition for the request, then one motion step
            // per update while travelling.
            return true;
        }
        acceleration+=.01f;
        if(acceleration>32)acceleration=32;
        velocity+=acceleration;
        if(velocity>6)velocity=6;
        float remaining=velocity;
        const auto beforeAt=at,beforeToward=toward;
        const float beforeX=x,beforeY=y;
        while(remaining>0) {
            if(at==toward) {
                if(heading>0?at+1u==count:at==1){stopped=true;break;}
                toward=at+heading;
            }
            float dx=path[toward].x-x,dy=path[toward].y-y;
            float length=distance(dx*dx+dy*dy);
            if(length<=remaining) {
                at=toward;x=path[at].x;y=path[at].y;
                remaining-=length;
            } else {
                float step=remaining/length;
                x+=dx*step;y+=dy*step;
                remaining=0;
            }
            if((heading>0?toward+1u==count:toward==1) && nearStop(path,count,x,y)) {
                stopped=true;
                break;
            }
        }
        if(stopped) {
            // A hit rolls back the complete predicted step, even if it
            // would cross a bend. A held key cannot restart the same trip.
            at=beforeAt;toward=beforeToward;x=beforeX;y=beforeY;
            lastStop=heading;heading=0;
            velocity=acceleration=0;
        }
        return true;
    }
};
struct Switch {
    int x,top;
    bool touched(float px,float feet,bool hit,bool pound) const {
        if(px<x-5 || px>x+21)return false;
        return (hit && feet>=top+20 && feet<=top+49) ||
               (pound && feet>=top-2 && feet<=top+2);
    }
};
}
