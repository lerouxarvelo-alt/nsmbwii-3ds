#pragma once
// EN_CLOUDLT (Wii profile 396). Each source rectangle owns 75 independently
// rotating puffs. A player parts the cloud locally and it gradually closes.
namespace wii_mist {
struct Site {
    unsigned short level;
    unsigned char area,zone;
    unsigned short x,y,width,height,location;
};
constexpr unsigned count=75;
constexpr unsigned slots=8;
constexpr unsigned maxRendered=192;

struct View {
    float left,top,right,bottom;
    bool touches(float x,float y,float margin) const {
        return x>=left-margin && x<=right+margin && y>=bottom-margin && y<=top+margin;
    }
    bool intersects(const Site& site) const {
        return site.x<=right+64 && site.x+site.width>=left-64 &&
               -float(site.y)>=bottom-64 && -float(site.y+site.height)<=top+64;
    }
};

struct Player {
    float x,y;
    float force;
};

static inline float minimum(float a,float b) {return a<b?a:b;}
static inline float maximum(float a,float b) {return a>b?a:b;}
static inline float length(float n) {
#if defined(__arm__) && defined(__VFP_FP__)
    float root;
    asm("vsqrt.f32 %0,%1":"=t"(root):"t"(n));
    return root;
#else
    return __builtin_sqrtf(n);
#endif
}
static inline float sine(unsigned phase) {
    unsigned n=phase&32767;
    if(n>16384)n=32768-n;
    float a=float(n)*(3.14159265358979323846f/32768.f);
    float t=a*a;
    float y=a*(1+t*(-1.f/6+t*(1.f/120+t*(-1.f/5040+t*(1.f/362880-t/39916800)))));
    return (phase&32768)?-y:y;
}

// Keep the original high and low carry accumulation local to this effect.
// Never consume game RNG, so adding scenery cannot alter enemy movement.
struct Random {
    unsigned state;
    unsigned next() {
        unsigned long long r=1664525ull*state+1013904223u;
        state=unsigned(r)+unsigned(r>>32);
        return state;
    }
    float fraction() {return float(next()>>9)/8388608.f;}
};

struct Puff {
    float x,y,radius,dx,dy,vx,vy;
    unsigned short phase,step,timer;
    unsigned char opacity,state;
    enum : unsigned char {Rest, Parting, Hidden, Returning};

    void scatter(const Site& site,Random& random) {
        unsigned angle=unsigned(int(65535*(random.fraction()*2-1)));
        float ratio=.1f+.9f*random.fraction();
        float drift=.16f*random.fraction();
        x=site.x+.5f*site.width*(1+ratio*sine(angle));
        y=-site.y+.5f*site.height*(ratio*sine(angle+16384)-1);
        radius=35*((site.width+site.height)/150.f)*(1-.5f*ratio);
        radius=maximum(20,minimum(radius,50));
        dx=dy=vx=vy=0;
        phase=random.next()>>16;
        step=static_cast<unsigned short>(drift*1000);
        timer=0;opacity=255;state=Rest;
    }

    void advance(const Player& p,bool sample) {
        float a=x-p.x,b=y-(p.y+10);
        float square=a*a+b*b;
        float reach=30+120*p.force;
        if(sample && square<reach*reach) {
            if(square<900) {
                if(state!=Parting)timer=600;
                if(state!=Parting && state!=Hidden)state=Hidden;
            } else {
                float distance=length(square);
                timer=static_cast<unsigned short>(400*(2-distance/120));
                if(state!=Parting && state!=Hidden) {
                    // Remember the first contact, even if the player reverses.
                    float strength=5*(.3f+.7f*(1-minimum(distance/150,1)))/distance;
                    vx=strength*a;vy=strength*b;state=Parting;
                }
            }
        }
        if(state==Parting || state==Hidden) {
            if(state==Parting && opacity){dx+=vx;dy+=vy;}
            opacity=opacity>17?opacity-17:0;
            if(timer)--timer;
            else {state=Returning;dx=dy=0;}
        }
        if(state==Returning) {
            if(opacity>=253){opacity=255;state=Rest;}
            else opacity+=2;
        }
        phase=static_cast<unsigned short>(phase+step);
    }
    void corner(float& u,float& v) const {
        float wave=sine(phase);
        unsigned angle=unsigned(int(8000.13f*wave));
        float r=radius*(1+.15f*wave);
        u=r*sine(angle);
        v=r*sine(angle+16384);
    }
};

struct Cluster {
    const Site* site;
    Puff puffs[count];
    void fill(const Site& region) {
        site=&region;
        Random random{unsigned(region.level)*65537u+region.x+region.location*0x9e3779b9u};
        for(auto& puff:puffs)puff.scatter(region,random);
    }
};

struct Field {
    Cluster active[slots];
    unsigned frame;
    float force;
    void reset() {
        frame=0;force=0;
        for(auto& group:active)group.site=nullptr;
    }
    void update(unsigned key,unsigned area,unsigned zone,const View& screen,
                Player hero,const Site* records,unsigned size) {
        ++frame;
        if(hero.force>0) {
            float delta=(hero.force-force)*.25f;
            force+=maximum(-.1f,minimum(.1f,delta));
        } else force=0;
        hero.force=force;
        for(auto& group:active) {
            auto* s=group.site;
            if(s && (s->level!=key || s->area!=area || s->zone!=zone || !screen.intersects(*s)))
                group.site=nullptr;
        }
        for(unsigned i=0;i<size;++i) {
            const auto& region=records[i];
            if(region.level!=key || region.area!=area || region.zone!=zone ||
               !screen.intersects(region))continue;
            Cluster* vacant=nullptr;
            Cluster* found=nullptr;
            for(auto& group:active) {
                if(group.site==&region){found=&group;break;}
                if(!group.site && !vacant)vacant=&group;
            }
            if(!found && vacant){vacant->fill(region);found=vacant;}
            if(!found)continue;
            for(auto& puff:found->puffs)
                if(screen.touches(puff.x,puff.y,64))puff.advance(hero,(frame&3)==0);
        }
    }
    template<class Emit>
    unsigned visible(const View& view,Emit emit) const {
        unsigned n=0;
        // Interleave dense banks at the screen edge to distribute any
        // oversubscription of the 3DS ring buffer across all visible sites.
        for(unsigned i=0;i<count;++i)for(const auto& bank:active) {
            if(!bank.site)continue;
            const auto& p=bank.puffs[i];
            if(p.opacity==0 || !view.touches(p.x+p.dx,p.y+p.dy,p.radius*1.15f))continue;
            emit(p,i%3);
            if(++n==maxRendered)return n;
        }
        return n;
    }
};
}
