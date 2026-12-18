#pragma once
// Include within campaign after the camera and route event adapters.
#if !WII_MAP_SOUNDS
#error "Build the ambient extension with scenery/friends/map_audio.py"
#endif
namespace map_sound {
enum Kind:unsigned char {Dirt,Rock,Cliff,Sand,Snow,Water,Cloud,Wood,Penguin,Rope,Iron,Vine};
struct Surface { short ax,ay,bx,by; unsigned char region; Kind kind; };
#include "MapSurfaces.inc"

static Kind material(int w,const Point& a,const Point& b){
    for(auto& s:surfaces){
        if(s.region!=w)continue;
        if((a.x==s.ax&&a.y==s.ay&&b.x==s.bx&&b.y==s.by)||
           (b.x==s.ax&&b.y==s.ay&&a.x==s.bx&&a.y==s.by))return s.kind;
    }
    return fallback[w-1];
}

static unsigned shoe(Kind floor,bool luigi,bool suit){
    using namespace wii_ambient;
    if(floor==Vine)return StepVine;
    if(suit&&floor!=Cliff&&floor!=Rope&&floor!=Iron)floor=Penguin;
    static constexpr unsigned steps[]={
        MapFoot,StepRock,StepCliff,StepSand,StepSnow,StepWater,StepCloud,
        StepWood,StepPenguin,StepRope,StepIron
    };
    return steps[floor]+unsigned(luigi);
}

static void step(){
    if(!trip.active||trip.cursor<0)return;
    int id=trip.legs[trip.cursor];
    const auto& e=links[absInt(id)-1];
#if TWIN_VINE_EVENTS
    const auto route=vines::route(trip.vineState,e);
    const Point* road=route.data;
    int count=route.count;
#else
    const Point* road=paths+e.path;
    int count=e.len;
#endif
    if(trip.point>=count-1)return;
    int k=id>0?trip.point:count-2-trip.point;
    const Point& a=road[k];
    const Point& b=road[k+1];
    if(b.mode==2)return;
    auto* ps=players();
    int form=ps?int(ps->players[0].powerup):record().ordinary;
    bool penguin=form==2&&record().costume==2;
    if(b.mode==1){
        if(!trip.frame)feedback(form==3?wii_ambient::MapJumpMini:
            !form?wii_ambient::MapJumpSmall:wii_ambient::MapJump);
        if(trip.frame&&trip.frame+1==trip.steps)
            feedback(penguin?wii_ambient::MapLandPenguin:wii_ambient::MapLand);
        return;
    }
    if(!trip.frame||mapFrames%12==0){
        static unsigned previous;
        if(mapFrames-previous<8)return;
        previous=mapFrames;
        Kind kind=material(world,a,b);
        feedback(shoe(kind,ps&&ps->players[0].playerID==1,penguin));
    }
}

// Call once per live map tick before the optional vine input handler.
static void tick(){
#if TWIN_VINE_EVENTS
    if(world==5&&vine_events::sequencePlusOne&&vine_events::elapsed()==1)
        feedback(wii_ambient::MapThorns);
#endif
#if TWIN_MAP_GROWTH
    if(world==6){
        for(auto& a:growth::pipes)if(growth::elapsed(a.stage,1)==a.delay){
            feedback(wii_ambient::PipeGrow);
            break;
        }
    }
#endif
#if TWIN_SWITCH_EVENTS
    if(world==3&&switch_press::tick()==2)
        feedback(redOn()?wii_ambient::MapBlocks:wii_ambient::MapBlocksOff);
#endif
    if(enterDelay==16&&(stage==Tower||stage==Castle))feedback(wii_ambient::DoorPush);
}
}
