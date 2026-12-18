#pragma once
// Include inside the campaign namespace after the Travel.hpp gate helpers.
namespace vines {
struct Road { unsigned char from,to,gate,offsetCount[6]; };
struct View { const Point* data; int count; };
#include "VinePaths.inc"
static constexpr unsigned savedIndex=63;
static unsigned state(const Record& r){
    unsigned n=r.events[savedIndex];
    return n<3?n:0;
}

// The selected route is fixed for the duration of a trip, even if an
// encounter interrupts travel or the player leaves and returns to the map.
static View route(unsigned mode,const Link& e){
    const auto& g=land(5);
    auto first=links+g.link;
    if(mode<3 && &e>=first && &e<first+g.nlinks){
        unsigned i=unsigned(&e-first);
        if(i<sizeof(roads)/sizeof(*roads)){
            const auto& a=roads[i];
            if(a.from==e.from&&a.to==e.to&&a.gate==e.gate){
                auto* pair=a.offsetCount+mode*2;
                return {points+pair[0],pair[1]};
            }
        }
    }
    return {paths+e.path,e.len};
}
static bool walkable(unsigned mode,int w,const Link& e){
    return w!=5||route(mode,e).count>=2;
}

// The source supplies five directed transitions. B to A passes through C.
static int clip(unsigned from,unsigned to){
    static constexpr signed char index[3][3]={{-1,0,1},{-1,-1,2},{3,4,-1}};
    return from<3&&to<3?index[from][to]:-1;
}

struct Step { int mode,id; };

// Find the shortest sequence of walks and authored transitions when a
// permanently unlocked destination cannot be reached in the current layout.
// Keep clear and alternate-clear gates intact in both directions.
static Step next(const Record& r,int from,int to){
    const auto& g=land(5);
    const int src=indexOf(g,from),dst=indexOf(g,to);
    if(src<0||dst<0||src==dst||g.count>maxStops||!unlocked(r,5,to))return {-1,-1};
    constexpr int capacity=3*maxStops;
    int parent[capacity],queue[capacity];
    for(int& i:parent)i=-1;
    const int origin=int(state(r))*maxStops+src;
    parent[origin]=origin;
    queue[0]=origin;
    int count=1;
    for(int u=0;u<count;++u){
        const int node=queue[u],mode=node/maxStops,pos=node%maxStops;
        if(pos==dst){
            int p=node;
            while(parent[p]!=origin)p=parent[p];
            return {p/maxStops,stop(g,p%maxStops).id};
        }
        auto visit=[&](int v){
            if(parent[v]<0){
                parent[v]=node;
                queue[count++]=v;
            }
        };
        const int here=stop(g,pos).id;
        for(int i=g.link;i<g.link+g.nlinks;++i){
            const Link& e=links[i];
            if((here!=e.from&&here!=e.to)||!gateOpen(r,5,e)||!walkable(mode,5,e))continue;
            int other=indexOf(g,here==e.from?e.to:e.from);
            if(other>=0)visit(mode*maxStops+other);
        }
        for(int j=0;j<3;++j)if(clip(mode,j)>=0)visit(j*maxStops+pos);
    }
    return {-1,-1};
}
}
