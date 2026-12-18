#pragma once

// Include after RouteEvents.hpp, within the map namespace.
namespace growth {
struct Pipe {
    unsigned short x, y;
    unsigned char u, v, w, h, stage, delay, direction, first, count;
};
struct Anchor {unsigned short x,y; unsigned char stage,gate;};
struct Stem {unsigned char tick; signed char dx,dy; unsigned char u,v,w,h;};
#include "GrowthData.inc"

#if TWIN_SKY_GATE
static constexpr int stemCount=3;
#else
static constexpr int stemCount=2;
#endif
static_assert(sizeof(anchors)/sizeof(anchors[0])>=stemCount,"Rebuild the World 7 map attachment table");

static int elapsed(unsigned course,unsigned gate){
    if(!(record().flags[world-1][course]&gate))return -1;
    if(route_events::pendingWorld==world&&route_events::pendingStage==course&&
       (route_events::newExits&gate))return mapFrames>64?int(mapFrames-64):0;
    return 65535;
}

static int stemIndex(int time){
    if(time<stems[0].tick)return -1;
    if(time>stems[growing-1].tick)return growing+((mapFrames>>2)&7u);
    int i=0;
    while(i+1<growing&&time>=stems[i+1].tick)++i;
    return i;
}

static void draw(Panes& p){
    if(world==6){
        for(int i=0;i<5;++i){
            auto* pane=p.numbered("WiyPipe",i);
            const auto& a=pipes[i];
            int t=elapsed(a.stage,1)-a.delay;
            int x=a.x-viewX,y=a.y-viewY;
            if(t<0||x>=400||y>=240||x+a.w<=0||y+a.h<=0){p.show(pane,false);continue;}
            int length=lengths[a.first+(t<a.count?t:a.count-1)];
            int offset=a.direction==2?a.w-length:0;
            int w=a.direction==1?a.w:length;
            int h=a.direction==1?length:a.h;
            p.blit(pane,x+offset,y,a.u+offset,a.v,w,h,w,h,128,64);
        }
    }else if(world==7){
        for(int i=0;i<stemCount;++i){
            auto* pane=p.numbered("WiyStem",i);
            const auto& a=anchors[i];
            int t=elapsed(a.stage,a.gate);
            int j=stemIndex(t);
            if(j<0){p.show(pane,false);continue;}
            const auto& clip=stems[j];
            int x=a.x+clip.dx-viewX,y=a.y+clip.dy-viewY;
            if(x>=400||y>=240||x+clip.w<=0||y+clip.h<=0){p.show(pane,false);continue;}
            p.blit(pane,x,y,clip.u,clip.v,clip.w,clip.h,clip.w,clip.h,128,128);
        }
    }
}
}
