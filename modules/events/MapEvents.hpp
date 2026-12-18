#pragma once
// Header-only simulation. Call step once per map tick. No renderer, SDK,
// or input object is required to exercise the world events.
namespace encounters {
struct Pixel { short x,y; };
struct Patrol { u8 world,id,a,b,motion,count;u16 start; };
#include "EventPoints.hpp"
enum Pattern : u8 { Loop, Trap, Bounce, Shot, Leap };
static bool arena(int s){return s>=33&&s<=35;}
static int index(int w){return 11+w;} // repopulation delay, measured in completed courses
static int variant(int w){return 20+w;}
static int active(int w){return 29+w;} // queued patrol, retained for retries
static bool cleared(const Record& r,int w,int s){return s&&(r.flags[w-1][s]&3);}
static void done(Record& r,int w,int s){
    if(arena(s)) {
        r.events[active(w)]=0;
        r.events[index(w)]=3;
        r.events[variant(w)]=u8((s-32)%3);
    }else if(mainCourse(s)){
        if(r.events[index(w)])--r.events[index(w)];
        r.events[active(w)]=0;
    }
}
static unsigned wrap(unsigned a,unsigned n){
    if(!n)return 0;
    auto x=unsigned(float(a)/float(n));
    unsigned v=a-x*n;
    return v<n?v:0;
}
struct Actor {
    int x,y;
    bool left,visible;
    u8 group;
    int cell;
    void move(const Patrol& p,unsigned t){
        const Pixel* path=waypoints+p.start;
        group=p.id;
        visible=true;
        t+=p.id*53;
        cell=(t/5)%8;
        if(p.motion==Trap){
            auto pos=path[wrap(t/140,p.count)];
            x=pos.x;y=pos.y;left=false;
            visible=t%140<120;
            return;
        }
        if(p.motion==Shot||p.motion==Leap){
            unsigned k=t%(p.motion==Shot?160:108);
            if(k>=80){visible=false;return;}
            int j=k<40?0:1;
            int f=k-j*40;
            auto a=path[j],b=path[j+1];
            int h=p.motion==Leap?(j?f*f:1600-(40-f)*(40-f)):f*40;
            x=a.x+(b.x-a.x)*f/40;y=a.y+(b.y-a.y)*h/1600;
            left=b.x<a.x;
            return;
        }
        const bool bounce=p.motion==Bounce;
        const int count=p.count;
        unsigned period=count>10?12:p.world==4?40:52;
        unsigned cycle=wrap(t,period*(bounce?2*(count-1):count));
        unsigned segment=unsigned(float(cycle)/float(period));
        bool back=bounce&&segment>=unsigned(count-1);
        int i=back?2*(count-1)-segment:segment;
        int j=back?i-1:(i+1<count?i+1:0);
        auto a=path[i],b=path[j];
        left=b.x<a.x;
        int n=cycle-period*segment;
        float f=float(n)/float(period);
        if(p.world==4)f=f>=.7f?1.f:f/.7f;
        x=int(.5f+a.x+(b.x-a.x)*f);y=int(.5f+a.y+(b.y-a.y)*f);
        if(p.world==4)y-=int(f*(1.f-f)*52);
        if(p.world==7)y-=(t/8)%4;
    }
    bool hit(int px,int py,int high)const{
        // Clusters of enemies near a node should be avoidable by timing a crossing.
        return visible&&absInt(x-px)<=11&&absInt(y-(py-high))<=10;
    }
};
#if TWIN_GRASSLAND
#include "Lookout.hpp"
#endif
struct Scene {
    Actor people[4];
#if TWIN_GRASSLAND
    Lookout watch;
    void step(const Record& r,int w,unsigned t,int nx=-1,int ny=-1){
#else
    void step(const Record& r,int w,unsigned t){
#endif
        for(auto& a:people)a.visible=false;
        if(!TWIN_EVENTS||w>8||r.events[index(w)])return;
        for(auto& p:patrols){
            if(p.world!=w)continue;
#if TWIN_GRASSLAND
            // Visible from the first camera pan. Route locks still keep the
            // player off the crossing until an actual path leads there.
            if(w==1&&p.count==4){
                watch.tick(people[p.id],p,nx,ny);
                continue;
            }
#endif
            if(!cleared(r,w,p.a)&&!cleared(r,w,p.b))continue;
            people[p.id].move(p,t);
        }
    }
    int encounter(Record& r,int w,const Trip& walk)const {
        if(!walk.active||w>8)return 0;
        for(auto& a:people)if(a.hit(walk.x,walk.y,walk.rise)){
            auto& pending=r.events[active(w)];
            if(!arena(pending))pending=33+(r.events[variant(w)]+a.group)%3;
            return pending;
        }
        return 0;
    }
};
}
