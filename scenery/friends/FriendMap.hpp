#pragma once

// Include after camera() within the map namespace. Reward and rescue state
// belong to the campaign. This presentation holds only a short-lived pan.
namespace friends {
struct Tile { unsigned char u,v,w,h; };
struct Pose { signed char x,y; unsigned char w,h; };
#include "FriendsData.inc"
static_assert(sizeof(tiles)/sizeof(Tile)==5,"Regenerate Toad houses");
static_assert(sizeof(balloon)/sizeof(Pose)==90,"Regenerate the distress bubble");
static_assert(sizeof(roof)/sizeof(Pose)==31&&sizeof(base)/sizeof(Pose)==31,"Rebuild house animation");

}
#include "FriendIntro.hpp"
namespace friends {
static int ticks,region,announced;

static void reset(){
    ticks=region=announced=0;
    friend_intro::reset();
}
static void begin(){
    ticks=0;
    region=world;
}

static int gift(){
    int id=house(record(),world);
    return id>=1&&id<=3?id:0;
}
static bool boardGift(){
    return land(world).count<=15&&gift();
}

static const Stop* waiting(){
    if(friend_intro::hideHelp())return nullptr;
    auto& g=land(world);
    int id=target(record(),world);
    int i=indexOf(g,id);
    if(i<1||id<1||!unlocked(record(),world,id))return nullptr;
    return &stop(g,i);
}

static bool update(bool skip){
    if(friend_intro::update(skip))return true;
    if(!region){
#if TWIN_AMBIENT
        if(!bag&&!enterDelay&&!ripple&&!danger&&mapFrames>=75){
            const Stop* s=waiting();
            if(s&&announced!=s->id&&s->x-viewX>=18&&s->x-viewX<382&&
               s->y-viewY>=46&&s->y-viewY<236){
#if WII_MAP_SOUNDS
                feedback(wii_ambient::HelpMark);
#else
                feedback(wii_ambient::ToadHelp);
#endif
                announced=s->id;
            }
        }
#endif
        return false;
    }
    if(region!=world||!gift()||trip.active||skip||++ticks>=100){
        region=0;
        camera();
        return skip;
    }
    // Ease to Start, use the original 30-tick pop, pause, then ease back.
    auto& g=land(world);
    const auto& s=stop(g,0);
    int n=ticks>76?100-ticks:ticks>24?24:ticks;
    int k=n*n*(72-2*n);
    int x=(trip.x*(13824-k)+s.x*k+6912)/13824;
    int y=(trip.y*(13824-k)+s.y*k+6912)/13824;
#if TWIN_CAMERA
    framing::lens.aim(x,y);
#endif
    viewX=bound(x-200,0,int(g.width)-400);
    viewY=bound(y-139,0,int(g.height)-240);
    if(ticks==25){
#if WII_MAP_SOUNDS
        feedback(wii_ambient::HouseAppear);
#elif TWIN_AMBIENT
        feedback(wii_ambient::ToadGift);
#else
        feedback(0x01000458);
#endif
    }
    return true;
}

static void draw(Panes& p,const char* name,int tile,const Pose& a,int x,int y){
    x+=a.x;y+=a.y;
    if(!a.w||!a.h||x>=400||y>=240||x+a.w<=0||y+a.h<=0){
        p.show(name,false);return;
    }
    auto& c=tiles[tile];
    p.blit(p.l->getPane(name),x,y,c.u,c.v,c.w,c.h,a.w,a.h,128,64);
}

#if TWIN_HOUSE_EVENTS
#include "HouseDust.hpp"
#include "HouseReturn.hpp"
#endif

static void drawMap(Panes& p){
    friend_intro::draw(p);
#if TWIN_HOUSE_EVENTS
    showHouseReturn(p);
#endif
    int id=gift();
    if(id){
        auto& s=stop(land(world),0);
        int t=region==world?bound(ticks-24,0,30):30;
        draw(p,"WiyStump",1,base[t],s.x-viewX,s.y-viewY-13);
        draw(p,"WiyGift",1+id,roof[t],s.x-viewX,s.y-viewY-13);
    }else{
        p.show("WiyStump",false);
        p.show("WiyGift",false);
    }
    const Stop* s=waiting();
    if(!s){p.show("WiyHelp",false);return;}
    int x=s->x-viewX,y=s->y-viewY;
#if TWIN_SWITCH_EVENTS
    if(world==3&&s->id==4)y+=switch_press::stopOffset();
#endif
    bool close=absInt(trip.x-s->x)<25&&absInt(trip.y-s->y)<38;
    if(close)x+=x>350?-29:29;
    int bottom=y-(close?19:7);
    if(x>0&&x<400&&bottom<76&&(x<133||x>282)){
        // Keep rescue artwork clear of the lives panel and coin readout.
        if(x<133&&bottom<95)x=137;
        if(x>282)x=280;
    }
    draw(p,"WiyHelp",0,balloon[mapFrames%90],x,bottom);
}

static void drawBoard(Panes& p,bool hidden){
    auto* help=p.l->getPane("WiyHelpTag");
    auto* tag=p.l->getPane("WiyGiftTag");
    auto& g=land(world);
    const Stop* s=waiting();
    if(!hidden&&s){
        int j=indexOf(g,s->id)-1;
        int x=11+j%5*60,y=81+j/5*40;
        p.blit(help,x+39,y+1-((mapFrames>>4)&1),202,25,22,22,19,19,256,128);
    }else p.show(help,false);
    if(!hidden&&boardGift()){
        // Stop zero has no normal board slot. Borrow the empty last cell,
        // keeping all stage indices and their saved positions unchanged.
        int skin=(trip.active?trip.end:focus)==0?3:5;
        p.tile(p.numbered("WiySlot",14),251,161,322+62*(skin%3),42*(skin/3),59,39);
        int type=gift()==1?0:gift()==2?3:4; // Match, 1-Up or Star
        p.blit(p.numbered("WiyLabel",14),256,172,50*type,81,50,15,50,15,256,128);
        p.blit(tag,294,161,1+16*(gift()-1),241,14,14,16,16,512,256);
    }else p.show(tag,false);
}
}
