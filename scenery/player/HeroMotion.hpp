#pragma once

// Both avatars use the same cell index. The selected layout owns the texture.
namespace hero_motion {
struct Cell {
    unsigned short u, v;
    signed char dx, dy;
    unsigned char w, h;
};
#include "HeroData.inc"
static_assert(sizeof(cells)/sizeof(cells[0])==120, "Rebuild the map character sheets");

#if TWIN_CLIMB
#include "Climb.hpp"
#endif

static int pose(unsigned clock, int direction, bool walk, bool jump, bool falling, int form) {
    if(!jump && !walk) return (form==5?clock/7:clock/42)&1;
    return 2+6*direction+(jump ? 4+int(falling) : int((clock/5)&3));
}

static void draw(Panes& p,int x,int y,int height,int form,bool mini){
    bool walk=trip.active;
    int direction=walk ? trip.direction : 0;
#if TWIN_MAP_ARRIVAL
    if(arrival::state.live){
        const auto hero=arrival::state.player();
        walk=hero.walk;
        direction=walk?hero.dir:0;
    }
#endif
#if TWIN_GRASSLAND
    const int approach=grassland::entryTick();
    if(approach>=0){
        if(approach>=17){
            p.show("WiyShadow",false);p.show("WiyMario",false);
#if TWIN_AVATARS
            p.show("WiyPlayer",false);
#endif
            return;
        }
        // Walk up the steps facing into the arch. Reduce perspective size
        // about the soles, so the feet and the contact shadow stay together.
        direction=2;walk=true;height=0;
        const float progress=grassland::ease((approach-1)/16.f);
        y-=int(progress*(stage==Tower?14.f:16.f)+.5f);
        float fraction=1.f-.19f*progress-.41f*grassland::ease((approach-9)/8.f);
        p.left=x-(x-p.left)/fraction;
        p.top=y-(y-p.top)/fraction;
        p.scale*=fraction;
    }
#endif
#if TWIN_GRASSLAND
    if(world==1){
        // Match the small walker's height to a course marker. Scale about
        // the soles so the shadow, headroom and travel coordinates agree.
        const float factor=mini?.78f:(form==0?.635f:.718f);
        p.left=x-(x-p.left)/factor;
        p.top=y-(y-p.top)/factor;
        p.scale*=factor;
    }
#endif
    bool falling=walk && trip.frame*2>=trip.steps;
    if(enterDelay)falling=enterDelay<=9;
    if(danger)falling=danger<=19;
    bool left=direction==1 && trip.facing<0;
#if TWIN_UNLOCKS
    if(reveal.visible() && !walk && !enterDelay)falling=reveal.tick>=11;
    if(reveal.launch()){
        direction=1;
        left=falling=false;
    }
#endif
#if TWIN_TRANSIT
    const auto ride=transit::transfer(trip);
    if(ride.hidden()){
        p.show("WiyMario",false);
        p.show("WiyShadow",false);
#if TWIN_AVATARS
        p.show("WiyPlayer",false);
#endif
        return;
    }
    if(ride.active()){
        left=false;
        if(ride.pipe){
            direction=0;
            height=ride.lift();
            falling=(ride.edge()>=5)==(ride.tick<transit::duration/2);
        }else{
            direction=ride.a->y<ride.b->y?2:0;
            y+=ride.slide();
        }
    }
    const bool submerged=ride.sink();
#else
    constexpr bool submerged=false;
#endif
#if TWIN_CLIMB
    if(height<=1&&!submerged&&climbing::draw(p,x,y,form,mini)){
#if TWIN_AVATARS
        p.show("WiyPlayer",false);
#endif
        return;
    }
#endif
    // Keep the shadow on the road even when a jump lifts the actor. The
    // caller has already moved both to the top of a raised switch.
    if(height<50&&!submerged
#if TWIN_GRASSLAND
        &&approach<12
#endif
       ){
        int w=mini?15-height/5:28-height/3;
        int h=mini?6-height/12:10-height/7;
        p.blit(p.l->getPane("WiyShadow"),x-w/2,y-h/2,0,146,28,10,w,h);
    }else p.show("WiyShadow",false);
    const bool jump=!submerged&&(enterDelay||danger||height>2)
#if TWIN_GRASSLAND
        &&approach<0
#endif
        ;
#if TWIN_AVATARS
    if(height<=320&&!submerged&&walker::pose(p,x,y,height,form,mini,direction,walk,jump,falling,left))return;
    p.show("WiyPlayer",false);
#endif
    if(height>320){p.show("WiyMario",false);return;}
    const int index=20*form+pose(mapFrames,direction,walk&&!submerged,jump,falling,form);
    const Cell& c=cells[index];
    int w=c.w,h=c.h,dx=c.dx,dy=c.dy;
    if(mini){w=(w+1)/2;h=(h+1)/2;dx/=2;dy/=2;}
    int srcH=c.h;
#if TWIN_TRANSIT
    if(submerged){
        dy+=mini?ride.depth()/2:ride.depth();
        if(dy>=0){p.show("WiyMario",false);return;}
        if(h>-dy){
            h=-dy;
            srcH=mini?h*2:h;
        }
    }
#endif
    p.blit(p.l->getPane("WiyMario"),x+(left?-dx-w:dx),y-height+dy,
           left?c.u+c.w:c.u,c.v,left?-int(c.w):int(c.w),srcH,w,h,256,512);
}
}
