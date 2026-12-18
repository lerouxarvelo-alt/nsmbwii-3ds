#pragma once
// Include after recordPosition() in the map runtime.
namespace vine_events {
struct Cell { unsigned short u,v; signed char dx,dy; unsigned char w,h; };
struct Key { unsigned char angle,coverage; };
struct Plant {
    short x,y;
    unsigned char rest,mask,axis,cells[12];
    signed char curves[5];
};
#include "VineData.inc"
static_assert(sizeof(plants)/sizeof(*plants)==22,"Vine layout pane count changed");

static unsigned start;
static int sequencePlusOne,goalPlusOne;
static void reset(){
    start=0;
    sequencePlusOne=goalPlusOne=0;
}
static unsigned elapsed(){
    return mapFrames<start?0u:mapFrames-start;
}
static void change(Record& r,unsigned mode){
    int index=vines::clip(vines::state(r),mode);
    if(index<0)return;
    r.events[vines::savedIndex]=static_cast<unsigned char>(mode);
    sequencePlusOne=index+1;
    start=mapFrames<64?64:mapFrames;
}
static void completed(Record& r){
    if(world!=5||!mainCourse(stage))return;
    // Use a repeatable A -> B -> C cycle. The remaining two supplied
    // transitions are used for alternate paths to unlocked destinations.
    unsigned mode=vines::state(r);
    change(r,mode==2?0:mode+1);
}

static bool detour(Record& r,int target){
    if(world!=5||trip.active||target==focus||!unlocked(r,5,target))return false;
    const auto step=vines::next(r,focus,target);
    if(step.mode<0)return false;
    if(step.id!=focus){
        if(!trip.plan(r,5,focus,step.id))return false;
    }else {
        change(r,step.mode);
        recordPosition();
    }
    goalPlusOne=target+1;
    return true;
}

// Allow the regular map controller to advance the current walk. A fresh
// key or tap can skip a transition, including during a multi-leg detour.
static bool handle(const Pad& pad){
    if(world!=5){
        reset();
        return false;
    }
    if(sequencePlusOne){
        if(elapsed()<90&&!pad.hit&&!pad.tap)return goalPlusOne!=0;
        sequencePlusOne=0;
    }
    if(!goalPlusOne||trip.active)return false;
    int target=goalPlusOne-1;
    goalPlusOne=0;
    if(focus==target)return false;
    auto& r=record();
    if(!trip.plan(r,5,focus,target)&&!detour(r,target)){
        errorTimer=70;
        feedback(0x010003fc);
    }
    return true;
}

struct Image { int x,y,w,h,u,v; };
static Image frame(const Plant& plant,unsigned mode,int sequence,unsigned tick){
    unsigned angle=plant.rest,coverage=0;
    if(mode<3&&(plant.mask&(1u<<mode)))coverage=64;
    if(sequence>=0&&sequence<5&&tick<90){
        int curve=plant.curves[sequence];
        if(curve>=0){
            const auto& key=keys[curve*91+tick];
            angle=key.angle;
            coverage=key.coverage;
        }
    }
    const Cell& cell=cells[plant.cells[angle]];
    Image q{plant.x+cell.dx,plant.y+cell.dy,cell.w,cell.h,cell.u,cell.v};
    int cut=int(((64-coverage)*(plant.axis<2?cell.w:cell.h)+32)>>6);
    // The tip stays visible as each rotating shaft retracts into the ground.
    if(plant.axis<2){
        q.w-=cut;
        if(plant.axis==0)q.u+=cut;
        else q.x+=cut;
    }else{
        q.h-=cut;
        if(plant.axis==2)q.y+=cut;
        else q.v+=cut;
    }
    return q;
}
static void draw(Panes& p){
    if(world!=5)return;
    unsigned mode=vines::state(record()),tick=elapsed();
    for(int i=0;i<22;++i){
        auto* pane=p.numbered("WiyVine",i);
        auto q=frame(plants[i],mode,sequencePlusOne-1,tick);
        q.x-=viewX;
        q.y-=viewY;
        if(q.w<=0||q.h<=0||q.x>=400||q.y>=240||q.x+q.w<=0||q.y+q.h<=0){
            p.show(pane,false);
            continue;
        }
        p.blit(pane,q.x,q.y,q.u,q.v,q.w,q.h,q.w,q.h,256,512);
    }
}
}
