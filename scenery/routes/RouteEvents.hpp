#pragma once
// Include inside the map namespace after record(). Only new exits start a
// transition. All stable poses come from the existing per-stage clear flags.
namespace route_events {
struct Map { unsigned short first,count,width,height; };
struct Track { unsigned short first,count,duration; unsigned char gateStage,gate; };
struct Pose {
    unsigned short tick;
    short x,y;
    unsigned char w,h,u,v,du,dv;
};
struct Road {
    unsigned short stage,gate,axis,start,end,x,y,w,h,u,v,du,dv;
};
struct Spot { unsigned short u,v,w,h; };
#if TWIN_GRASSLAND
struct Cluster { unsigned short x,y,w,h,channel,first; };
struct Pulse { unsigned char flowers,mushrooms; };
struct Panel { unsigned short x,y,w,h,u,v,du,dv; };
#endif
#include "RouteData.inc"

static unsigned pendingWorld,pendingStage,newExits,duration;

static void reset(){
    pendingWorld=pendingStage=newExits=duration=0;
}

static void begin(unsigned previous,unsigned flags){
    pendingWorld=world;
    pendingStage=stage;
    newExits=flags&~previous&3u;
    duration=0;
    if(world<1||world>9)return;
    const Map& m=maps[world];
    for(unsigned i=0;i<m.count;++i){
        const Track& track=tracks[m.first+i];
        if(track.gateStage==stage&&(track.gate&newExits)&&track.duration>duration)
            duration=track.duration;
    }
}

// Keep the stock lead-in and return. Stretch the 54 trail updates between
// ticks 14 and 68 to follow the longer source animations. The caller skips
// the entire ripple update on a held frame, so no sound can retrigger.
static bool advance(){
    if(pendingWorld!=world||duration<=90||ripple>96||ripple<=42)return true;
    if(mapFrames<=78)return false;
    return (mapFrames-78u)*54u>=(duration-14u)*(97u-ripple);
}

static const Pose* atTick(const Track& track,unsigned tick){
    // One binary search per moving piece. A negative interval before the
    // first nonempty pose means leave the closed base alone.
    unsigned lo=track.first,hi=lo+track.count;
    while(lo<hi){
        unsigned m=(lo+hi)/2;
        if(poses[m].tick<=tick)lo=m+1;
        else hi=m;
    }
    return lo>track.first?&poses[lo-1]:nullptr;
}

static const Pose* resolve(const Track& track){
    if(!(record().flags[world-1][track.gateStage]&track.gate))
        return atTick(track,0);
    if(pendingWorld==world&&pendingStage==track.gateStage&&(newExits&track.gate)){
        // First 64 frames are reserved for Gold's transition to the map.
        unsigned tick=mapFrames>64?mapFrames-64:0;
        return atTick(track,tick);
    }
    return &poses[track.first+track.count-1];
}

// Clip each source-material branch in camera space, including the two
// independent exits from 1-3. The atlas need not change as the road opens.
static void drawRoads(Panes& p,int progress){
    if(world!=1)return;
    int index=0;
    for(const auto& r:roads){
        auto* pane=p.numbered("WiyRoad",index++);
        int x=r.x-viewX,y=r.y-viewY;
        if(!(record().flags[0][r.stage]&r.gate)||x>=400||y>=240||x+r.w<=0||y+r.h<=0){
            p.show(pane,false);
            continue;
        }
        int w=r.w,h=r.h,u=r.u,v=r.v,du=r.du,dv=r.dv;
        if(pendingWorld==1&&pendingStage==r.stage&&(newExits&r.gate)&&progress<r.end){
            if(progress<=r.start){p.show(pane,false);continue;}
            float fraction=float(progress-r.start)/(r.end-r.start);
            if(r.axis==0||r.axis==3){
                w=int(w*fraction+.5f);
                du=int(du*fraction+.5f);
                if(r.axis==3){x+=r.w-w;u+=r.du-du;}
            }else{
                h=int(h*fraction+.5f);
                dv=int(dv*fraction+.5f);
                if(r.axis==1){y+=r.h-h;v+=r.dv-dv;}
            }
        }
        if(w<1||h<1||du<1||dv<1||x>=400||y>=240||x+w<=0||y+h<=0){
            p.show(pane,false);
            continue;
        }
        p.blit(pane,x,y,u,v,du,dv,w,h,512,128);
    }
}
template<class Pane>
static void spot(Panes& p,Pane* pane,int x,int y,int color,int size){
    int w=(size*6+2)/5,h=(w*8+6)/13;
#if TWIN_GRASSLAND
    // The original course-open material peaks halfway through a 120 tick
    // cycle. A quantized red highlight holds briefly at the top. Reuse the
    // route texture and keep older static five-state pages compatible.
    if(world==1 && sizeof(stops)/sizeof(Spot)==12){
        // The source medal is 46 pixels on an 836-wide frame. Allow for
        // antialias padding in the cell and the 3DS camera's optical height.
        w=(size*11+5)/10;
        h=(size*3+2)/5;
        if(color==1){
            int tick=(mapFrames+54)%120;
            int step=((tick>60?120-tick:tick)+3)/6;
            if(step<7)color=5+step;
        }
    }
#endif
    const Spot& t=stops[color];
    if(x+w/2<=0||x-w/2>=400||y+h/2<=0||y-h/2>=240){p.show(pane,false);return;}
    p.blit(pane,x-w/2,y-h/2,t.u,t.v,t.w,t.h,w,h,512,128);
}

static void draw(Panes& p){
    if(world<1||world>9)return;
    const Map& m=maps[world];
    if(!m.count)return;
    unsigned panes=world==8?9u:4u;
    for(unsigned i=0;i<panes;++i){
        auto* pane=p.numbered("WiyRoute",i);
        const Pose* pose=i<m.count?resolve(tracks[m.first+i]):nullptr;
        if(!pose){
            p.show(pane,false);
            continue;
        }
        int x=pose->x-viewX,y=pose->y-viewY;
        if(x>=400||y>=240||x+pose->w<=0||y+pose->h<=0){
            p.show(pane,false);
            continue;
        }
        p.blit(pane,x,y,pose->u,pose->v,pose->du,pose->dv,pose->w,pose->h,m.width,m.height);
    }
}
}
