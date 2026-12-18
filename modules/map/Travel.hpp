#pragma once
#include "Routes.hpp"

enum {Normal=1, Alternate=2, Coins=28, Canon=36, Tower=22, Ghost=21, Castle=24, Ship=38, Switch=30, Gate=0};
static constexpr int maxStops=16;
#if TWIN_HOUSE_EVENTS
#include "HouseStops.hpp"
#endif
// Map-only doors share their canonical course's clears, coins and lives.
static int courseOf(int s){
#if TWIN_SKY_GATE
    if(s==25)return Castle;
#endif
    return s;
}
static bool mainCourse(int s){return (s>0&&s<=8)||s==Tower||s==Ghost||s==Castle||s==Ship;}
static bool collectibleCourse(int s){
#if TWIN_COIN_HUNT
    if(s==20)return true;
#endif
    return mainCourse(s);
}
static bool house(int s){return s>=26&&s<=29;}
static int finish(int w){return w==4||w==6?Ship:Castle;}
static int warpTarget(int w){return w<3?5:w<5?6:w<7?8:0;}
static const Region& land(int w){return regions[w-1];}
static const Stop& stop(const Region& g,unsigned i){return stops[g.start+i];}
static int indexOf(const Region& g,int id){
    for(int i=0;i<g.count;++i)if(stop(g,i).id==id)return i;
    return -1;
}
static int tally(const Record& r,int w,int& total){
    int n=0;total=0;
    auto& g=land(w);
    for(int i=0;i<g.count;++i){
        int stage=stop(g,i).id;
        if(!mainCourse(stage))continue;
        total+=3;
        u8 f=r.flags[w-1][stage];
        n+=((f>>2)&1)+((f>>3)&1)+((f>>4)&1);
    }
    return n;
}
static bool allCoins(const Record& r,int w){
    int n=0;int got=tally(r,w,n);return got==n;
}
static bool accessible(const Record& r,int w) {
    if(w<1||w>9)return false;
    if(w==1)return true;
#if TWIN_WORLD_ONE
    // Manual selection, warp destinations and first-clear transitions
    // use the same check. Never erase a flag from a longer campaign.
    (void)r;
    return false;
#else
    if(r.flags[w-2][finish(w-1)]&Normal)return true;
    for(int d=1;d<=6;++d)if(warpTarget(d)==w&&(r.flags[d-1][Canon]&Normal))return true;
    return false;
#endif
}
static bool gateOpen(const Record& r,int w,const Link& e){
    if(w==9)return (r.flags[7][Castle]&Normal)&&e.to<=8&&allCoins(r,e.to);
    if(!e.from)return true;
    return (r.flags[w-1][e.from]&e.gate)!=0;
}
static bool unlocked(const Record& r,int w,int s){
    if(!accessible(r,w))return false;
    if(s==0)return true;
    auto& g=land(w);
    for(int i=0;i<g.nlinks;++i){
        const auto& e=links[g.link+i];
        if(e.to==s&&gateOpen(r,w,e))return true;
    }
    return false;
}
static int resumeAt(const Record& r,int w){
    int id=r.events[w];
    if(id&&unlocked(r,w,id))return id;
    return unlocked(r,w,1)?1:0;
}
static int absInt(int a){return a<0?-a:a;}
static int bound(int n,int lo,int hi){return n<lo?lo:n>hi?hi:n;}

// Route IDs use a sign to retain the direction. Each segment reuses its
// original intermediate points, including the direction of each jump.
#if TWIN_VINE_EVENTS
#include "VineRoutes.hpp"
#endif
#if TWIN_TRANSIT
#include "Transit.hpp"
static constexpr int tunnelTicks=transit::duration;
#else
static constexpr int tunnelTicks=24;
#endif
struct Trip {
#if TWIN_VINE_EVENTS
    unsigned vineState;
#endif
    int legs[maxStops];
    int length,cursor,point,frame,steps;
    int x,y,rise,facing,end,direction;
    bool active;
    void reset(const Stop& base){
        x=base.x;y=base.y;active=false;rise=0;length=cursor=point=frame=steps=0;end=base.id;facing=1;direction=0;
    }
    bool plan(const Record& r,int w,int from,int to) {
        if(active||to==from||!unlocked(r,w,to))return false;
#if TWIN_VINE_EVENTS
        vineState=vines::state(r);
#endif
        const Region& g=land(w);
        const int first=indexOf(g,from),last=indexOf(g,to);
        if(first<0||last<0)return false;
        int back[maxStops]={},q[maxStops]={};
        int limit=1;
        q[0]=first;back[first]=0x7fff;
        for(int j=0;j<limit&&!back[last];++j){
            int at=stop(g,q[j]).id;
            for(int k=g.link;k<g.link+g.nlinks;++k){
                const auto& e=links[k];
                if((at!=e.from&&at!=e.to)||!gateOpen(r,w,e))continue;
#if TWIN_VINE_EVENTS
                if(!vines::walkable(vineState,w,e))continue;
#endif
                bool forward=at==e.from;
                int other=indexOf(g,forward?e.to:e.from);
                if(other<0||back[other]||limit>=maxStops)continue;
                back[other]=(forward?1:-1)*(k+1);
                q[limit++]=other;
            }
        }
        if(!back[last])return false;
        length=0;
        for(int j=last;j!=first;){
            if(j<0||length>=maxStops)return false;
            int id=back[j];legs[length++]=id;
            const auto& e=links[absInt(id)-1];
            j=indexOf(g,id>0?e.from:e.to);
        }
        end=to;cursor=length-1;point=frame=steps=0;active=length>0;
        return active;
    }
    bool advance(int& arrived){
        if(!active)return false;
        int id=legs[cursor];
        const Link& e=links[absInt(id)-1];
#if TWIN_VINE_EVENTS
        const auto road=vines::route(vineState,e);
        const Point* path=road.data;
        const int pathLength=road.count;
#else
        const Point* path=paths+e.path;
        const int pathLength=e.len;
#endif
        unsigned a=id>0?point:pathLength-1-point;
        unsigned b=id>0?a+1:a-1;
        const Point& p=path[a];const Point& q=path[b];
        const int move=path[id>0?b:a].mode;
        int dx=q.x-p.x,dy=q.y-p.y;
        if(dx)facing=dx<0?-1:1;
        direction=absInt(dx)>=absInt(dy)?1:(dy<0?2:0);
        if(!frame){
            int len=absInt(dx)+absInt(dy);
            steps=move==2?tunnelTicks:bound(length>1?(len+2)/6:(len+2)/3,move==1?8:2,36);
        }
        float f=float(++frame)/float(steps);
        if(move==2)f=f>=.5f?1.f:0.f;
        x=int(p.x+dx*f+.5f);y=int(p.y+dy*f+.5f);
        rise=move==1?int(f*(1.f-f)*44):((frame>>1)&1);
        if(frame<steps)return false;
        x=q.x;y=q.y;rise=0;
        frame=0;
        if(++point<pathLength-1){
#if TWIN_TRANSIT
            transit::join(*this);
#endif
            return false;
        }
        point=0;
        arrived=id>0?e.to:e.from;
        if(--cursor<0)active=false;
        return true;
    }
};

// Prefer an adjacent route in the indicated direction, then the closest
// unlocked stop in that half-plane. Touch can route to any open stop.
static int nearby(const Record& r,int w,int from,int dx,int dy){
    auto& g=land(w);
    int source=indexOf(g,from);
    if(source<0)return -1;
#if TWIN_HINT_THEATER
    // W1X0 is west of the arrow, then north through K011, K012, K013.
    // Follow the first segment in either direction. Never choose this
    // building from a different course via the half-plane fallback.
    if(w==1){
        if(from==46)return dy>0?Gate:-1;
        if(from==Gate)return dx<0?46:dx>0?1:-1;
    }
#endif
#if TWIN_GRASSLAND
    // At the fork the first visible leg and the final displacement differ.
    // Resolve only open branches here. Preserve ordinary navigation when
    // the castle can only be reached from one side.
    if(w==1){
        if(from==4&&dx>0&&dy<0&&unlocked(r,1,5))return 5;
        bool upper=(r.flags[0][5]&Normal)!=0;
        bool lower=(r.flags[0][6]&Normal)!=0;
        if(from==5&&dy>0&&dx>=0&&upper)return Castle;
        if(from==Castle&&dx<0&&upper)return 5;
        if(from==Castle&&dy>0&&lower)return 6;
    }
#endif
    auto& s=stop(g,source);
    int best=1000000,result=-1;
    for(int i=0;i<g.count;++i){
        auto& t=stop(g,i);
        if(t.id==from||!unlocked(r,w,t.id))continue;
#if TWIN_HINT_THEATER
        if(w==1&&t.id==46)continue;
#endif
        int x=t.x-s.x,y=t.y-s.y;
        int straight=x*dx+y*dy,side=absInt(x*dy-y*dx);
        if(straight<=0)continue;
        int cost=straight+side*3;
        bool connected=false;
        for(int k=g.link;k<g.link+g.nlinks;++k){
            auto& e=links[k];
#if TWIN_VINE_EVENTS
            if(!vines::walkable(vines::state(r),w,e))continue;
#endif
            if(((e.from==from&&e.to==t.id)||(e.from==t.id&&e.to==from))&&gateOpen(r,w,e))connected=true;
        }
        if(!connected
#if TWIN_TRANSIT
           &&transit::preferLink(w)
#endif
        )cost+=450;
        if(side>straight*2)cost+=530;
        if(cost<best){result=t.id;best=cost;}
    }
    return result;
}
static int nextWorld(const Record& r,int current,int direction){
    int w=current;
    for(int i=0;i<9;i++){
        w+=direction;if(w<1)w=9;if(w>9)w=1;
        if(accessible(r,w))return w;
    }
    return current;
}
