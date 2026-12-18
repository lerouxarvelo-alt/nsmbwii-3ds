#pragma once

namespace wii_flying {
constexpr unsigned tag=0x57460000u, wingKey=0x0706, rayKey=0x0505;
enum Kind : unsigned char { Wing, Heavy, Ray, Gate };
struct Route {
    Kind kind;
    short x,y;
    unsigned flags;
    int direction() const {
        return (flags&(kind==Ray ? 256 : 16)) ? -1 : 1;
    }
    unsigned group() const {return flags&15;}
    float halfWidth() const {
        return kind==Wing ? 24.f : kind==Heavy ? 48.f : 72.f;
    }
    float home() const {
        // Wii origin is at the tile center. Carry the high point of each shell.
        return -float(y)+(kind==Wing ? 10.f : 42.f);
    }
    float center(unsigned ticks) const {
        return x+8.f+direction()*float((flags>>8)&15)*.25f*ticks;
    }
};

struct Mesh {
    const char *key,*path;
    unsigned size,vertex,count,rest,transforms,bones,duration;
};

struct Ride {
    float offset,speed;
    bool occupied;
    unsigned char grace;
    unsigned impact;
    void step(bool heavy,bool rider,bool hard) {
        // Wii USA r2 d_enemiesNP, daEnPataMet, 0xe0bb8 and 0xe0f10.
        // The shell dips first, then rises or sinks under a rider's weight.
        if(impact)--impact;
        // Two crossing one-way lines can alternate ownership of one foot.
        // Ignore a single missed frame so a single landing dips only once.
        if(rider)grace=1;
        else if(grace) {--grace;return;}
        if(rider && !occupied) {
            speed=heavy?(hard?-1.5f:-1.f):(hard?-1.875f:-1.25f);
            impact=heavy?8:7;
        }
        if(rider) {
            speed+=.0625f;
            const float limit=heavy?-.5f:1.f;
            if(speed>limit)speed=limit;
            offset+=speed;
        } else if(occupied) {
            speed=0;
        } else if(offset!=0) {
            if(offset>0) {
                speed-=.0625f;
                if(speed<-.5f)speed=-.5f;
                offset+=speed;
                if(offset<=0)speed=offset=0;
            } else {
                speed+=.0625f;
                if(speed>.5f)speed=.5f;
                offset+=speed;
                if(offset>=0)speed=offset=0;
            }
        }
        occupied=rider;
    }
};

struct Chain {
    unsigned count;
    unsigned seen[3];
    bool land(unsigned index) {
        if(index>=96)return false;
        const auto bit=1u<<(index&31);
        auto& group=seen[index>>5];
        if(group&bit)return false;
        group|=bit;
        ++count;
        return true;
    }
    bool reward()const {return count && count%8==0;}
};

struct Arc {
    float x,y;
    bool visible;
    void sample(const Route& route,int age,float bottom) {
        // Wii USA r2 d_basesNP 0xf11e0, 0xf1310 and 0xf15c0. The first
        // sixteen ticks accelerate to cruise speed, then gravity takes over.
        const int t=age-int((route.flags>>8)&0xff0);
        visible=t>=0;
        x=route.x+8.f;y=-bottom-64.f;
        if(!visible)return;
        const int lane=(route.flags>>4)&3;
        const float vy=lane==0?.88f:lane==1?.95f:1.02f;
        const float ramp=t<16?t*(t+1)*(1.f/32):8.5f;
        const float cruise=t<16?0.f:float(t-16);
        x+=route.direction()*.6f*(ramp+cruise);
        y+=vy*(ramp+cruise)-.001f*cruise*(cruise+1);
        visible=y>=-bottom-64.f;
    }
};
}
