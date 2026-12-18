#pragma once
// Inside campaign, after the shared presentation data in FriendMap.hpp.
// Positions are W1-3, W1-2 and W1-1 from this build's route projection.
namespace friend_intro {
static bool pending;
static int tick;
static void reset(){pending=false;tick=0;}
static void begin(){
    tick=0;
    pending=world==1&&friends::target(record(),1)==1;
}
static bool active(){return pending&&tick>0;}
static bool hideHelp(){return pending&&tick<191;}

static int mix(int a,int b,int t,int duration){
    t=bound(t,0,duration);
    return a+(b-a)*t/duration;
}
static int ease(int a,int b,int t,int duration){
    t=bound(t,0,duration);
    return a+(b-a)*t*t*(3*duration-2*t)/(duration*duration*duration);
}
static const Stop& atStage(int id){
    const auto& g=land(1);
    return stop(g,indexOf(g,id));
}

static bool update(bool skip){
    if(!pending)return false;
    if(world!=1||focus!=3||trip.active||skip||tick>=236){
        reset();
        camera();
        return skip;
    }
    // Let the regular clear and unlock presentation finish first.
    if(ripple)return false;
    ++tick;
    int x=atStage(3).x,y=atStage(3).y;
    const auto& from=atStage(2);
    const auto& to=atStage(1);
    int midpoint=(x+from.x)/2;
    x=ease(x,midpoint,tick,26);
    x=ease(x,to.x,tick-99,64);
    x=ease(x,trip.x,tick-206,30);
#if TWIN_CAMERA
    framing::lens.aim(x,y);
#endif
    viewX=bound(x-200,0,int(land(1).width)-400);
    viewY=bound(y-139,0,int(land(1).height)-240);
#if WII_MAP_SOUNDS
    if(tick==24)feedback(wii_ambient::GoombaShow);
    if(tick==48)feedback(wii_ambient::GoombaLook);
    if(tick==72)feedback(wii_ambient::GoombaGrab);
    // The Wii course entry and mushroom house disappearance use the
    // same score at the same gain, with the same three tracks.
    if(tick==180)feedback(wii_ambient::HouseAway);
#endif
#if TWIN_AMBIENT
    if(tick==36||tick==103)feedback(wii_ambient::ToadHelp);
#endif
    return true;
}

static void cell(Panes& p,const char* name,int x,int y,int n,int size,bool flip){
    int u=1+32*(n%4),v=1+32*(n/4);
    p.blit(p.l->getPane(name),x-size/2,y-size*27/30,
           u+(flip?30:0),v,flip?-30:30,30,size,size,128,128);
}
static void shadow(Panes& p,const char* name,int x,int y,int w){
    p.blit(p.l->getPane(name),x-w/2,y-3,0,2,28,10,w,7,256,32);
}
static void draw(Panes& p){
    if(world!=1)return;
    bool scene=active(),visible=scene&&tick<191;
    bool chase=visible&&tick>=24;
    if(!visible)p.show("WiyRunaway",false);
    if(!chase)p.show("WiyKidnap",false);
    if(!visible||tick>=72)p.show("WiyRunShade",false);
    if(!chase||tick>=181)p.show("WiyKidShade",false);
    if(!visible||tick<36||tick>=60)p.show("WiyAlarm",false);
    if(!visible)return;
    const auto& from=atStage(2);
    const auto& to=atStage(1);
    int meet=(atStage(3).x+from.x)/2-viewX;
    int start=from.x-viewX,end=to.x-viewX;
    int floor=from.y-viewY;
    int enemyX=mix(start,meet,tick-49,23);
    enemyX=mix(enemyX,end,tick-102,60);
    int guestX=tick<72?mix(start,meet,tick,32):enemyX;
    int lift=tick<36?0:friends::guestArc[bound(tick-36,0,29)]/2;
    if(tick>=72)lift=friends::guestArc[bound(tick-72,0,29)]+mix(0,18,tick-72,25);
    int launch=tick<65?tick-24:tick-162;
    int bounce=launch>0&&launch<22?launch*(22-launch)/7:0;
    int size=bound(30-(tick-181)*3,3,30);
    if(tick>=162)lift=(lift+bounce)*size/30;
    if(tick<72)shadow(p,"WiyRunShade",guestX,floor,16);
    if(chase){
        if(tick<181)shadow(p,"WiyKidShade",enemyX,floor,bounce?15:23);
        if(tick<46)size=bound((tick-23)*3,4,30);
        cell(p,"WiyKidnap",enemyX,floor-bounce,(tick/4)&7,size,tick>=102);
    }
    int pose=tick<32?(tick/4)%4:tick<72?4+(lift>=4):
             tick<102?6+int(tick>=87):8+((tick-102)/5)%8;
    int y=floor-lift;
    cell(p,"WiyRunaway",guestX,y,pose,tick>=181?size:30,tick>=36);
    if(tick>=36&&tick<60)
        p.blit(p.l->getPane("WiyAlarm"),guestX-8,y-44,56,2,16,16,16,16,256,32);
}
}
