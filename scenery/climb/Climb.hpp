#pragma once
// Included inside hero_motion. The map owns the trip and both avatar panes.
namespace climbing {
struct Grip {
    unsigned short u,v;
    signed char dx,dy;
    unsigned char sw,sh,w,h;
};
struct Rung {
    short x,top,bottom;
    unsigned char region,vine;
};
#include "ClimbData.inc"
static_assert(sizeof(grips)/sizeof(grips[0])==12, "Rebuild map grips");

static const Rung* segment(int region,int x,int y){
    for(const auto& a:rungs)
        if(a.region==region&&x==a.x&&y>=a.top&&y<=a.bottom)return &a;
    return nullptr;
}

static bool draw(Panes& p,int x,int y,int form,bool mini){
    if(!trip.active||trip.direction==1||enterDelay||danger)return false;
    const Rung* a=segment(world,trip.x,trip.y);
    if(!a)return false;
    // Alternate hands by distance. A reversal keeps the same grip and an
    // accelerated long journey still reaches every rung.
    int step=trip.y/(mini?7:11);
    bool left=step&1;
    const Grip& c=grips[form+6*a->vine];
    int w=c.w,h=c.h,dx=c.dx,dy=c.dy;
    if(mini){w=(w+1)/2;h=(h+1)/2;dx/=2;dy/=2;}
    p.show("WiyShadow",false);
    p.blit(p.l->getPane("WiyMario"),x+(left?-dx-w:dx),y+dy,
           left?c.u+c.sw:c.u,c.v,left?-int(c.sw):int(c.sw),c.sh,w,h,256,512);
    return true;
}
}
