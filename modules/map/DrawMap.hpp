#pragma once
#include "MapCast.hpp"
#if TWIN_UNLOCKS
#include "Reveal.hpp"
#endif
static int special(int id){
    return id==Tower?0:id==Castle?1:id==Ghost?2:id==Ship?3:house(id)?4:id==Canon?5:id==Switch?6:id==Gate?7:
        id==20?9:8;
}
static void legend(Panes& p,nw::lyt::Pane* b,int id,int left,int y,bool small=false){
    if(id>0&&id<=8){
        p.blit(b,left+(small?14:0),y,20*id,small?24:0,20,21,small?20:19,small?18:22);
    }else{
        int d=small&&id==25?10:special(courseOf(id));
        if(small){
            if(id==26)d=8;
            if(id==46)d=11; // W1X0 Hint Theater
            if(id==28||(id==29&&(world==4||world==7)))d=9;
            p.blit(b,left+14,y,20*d,62,20,18,20,19);
        }else p.blit(b,left,y,d%5*50,62+d/5*18,50,18);
    }
}
static void digit(Panes& p,const char* name,int i,int x,int y,int n,int w=16,int h=21){
    p.blit(p.numbered(name,i),x,y,n*20,0,20,23,w,h);
}

#if TWIN_COIN_HUNT
#include "CoinDraw.hpp"
#endif
static void drawBoard(Panes& p){
    auto& r=record();
#if TWIN_GRASSLAND
    if(world==1){
#if TWIN_COIN_HUNT
        if(hunt::choice.open)route_board::challenge(p);
        else
#endif
        route_board::draw(p);
    }else
#endif
    {
    auto& g=land(world);
    int total,coins=tally(r,world,total);
#if TWIN_COIN_HUNT
    if(!hunt::choice.open)
#endif
    {
    for(int i=0;i<9;i++){
        bool opened=accessible(r,i+1);
        int a=opened?i:9;
        p.tile(p.numbered("WiyWorld",i),7+i*34,39,322+36*(a%5),86+34*(a/5),34,32);
        auto* lock=p.numbered("WiyLock",i);
        if(opened)p.show(lock,false);
        else p.blit(lock,14+i*34,43,20*(i+1),24,20,20,17,18);
    }
    p.tile(p.l->getPane("WiyCurrent"),6+(world-1)*34,38,322,156,36,33);
    }
    digit(p,"WiyName",0,75,5,world,20,22);
    p.blit(p.numbered("WiyName",1),103,7,226,24,24,24,19,19);
    digit(p,"WiyName",2,123,6,coins/10);digit(p,"WiyName",3,137,6,coins%10);
    digit(p,"WiyName",4,161,6,total/10);digit(p,"WiyName",5,175,6,total%10);
    digit(p,"WiyName",6,282,5,profile+1,18,22);
#if TWIN_COIN_HUNT
    if(hunt::choice.open)hunt::draw(p,r);
    else
#endif
    for(int j=0;j<15;++j){
        auto* frame=p.numbered("WiySlot",j);
        auto* text=p.numbered("WiyLabel",j);
        auto* stars=p.numbered("WiyCoins",j);
        if(j+1>=g.count){p.show(frame,false);p.show(text,false);p.show(stars,false);continue;}
        int v=stop(g,j+1).id;
        int x=11+(j%5)*60,y=81+(j/5)*40;
        bool can=unlocked(r,world,v);
        u8 bits=r.flags[world-1][courseOf(v)];
        bool selected=(trip.active?trip.end:focus)==v;
        int skin=selected?3:!can?0:bits&2?4:bits&1?2:1;
        p.tile(frame,x,y,322+62*(skin%3),42*(skin/3),59,39);
        legend(p,text,v,x+6,y+2,true);
        if(mainCourse(courseOf(v)))p.blit(stars,x+14,y+21,32*((bits>>2)&7),48,32,12);
        else if(v==46)p.blit(stars,x+5,y+19,200,0,50,15);
        else{
            // 1 and 3 have two red houses. In 4 and 7 the second is
            // another Star house. Keep the labels tied to the actual room.
            bool twoRed=world==1||world==3;
            bool twoStar=world==4||world==7;
            int tag=v==26?3:v==27?(twoRed?1:0):v==28?(twoStar?5:4):
                v==29?(twoStar?6:2):v==Canon?10:11;
            p.blit(stars,x+5,y+19,50*(tag%5),81+16*(tag/5),50,15);
        }
    }
    }
#if TWIN_UNLOCKS
    auto* route=p.l->getPane("WiyNew");
    if(reveal.count&&reveal.tick>=68&&reveal.tick<106&&!bag)p.tile(route,90,194,360,156,141,30);
    else p.show(route,false);
#endif
    auto* warn=p.l->getPane("WiyWarn");
    if(errorTimer)p.tile(warn,67,96,322,190,186,54);
    else p.show(warn,false);
#if TWIN_MILESTONES
    milestones::message(p,errorTimer);
#endif
#if TWIN_FRIENDS
#if TWIN_GRASSLAND
    if(world!=1)
#endif
    friends::drawBoard(p,bag
#if TWIN_COIN_HUNT
        ||hunt::choice.open
#endif
    );
#endif
    stockDraw(p);
}
#if TWIN_MAP_HUD
#include "MapMeters.hpp"
#endif
#if TWIN_MAP_ARRIVAL
#include "ArrivalDraw.hpp"
#endif
#if TWIN_GRASSLAND
#include "Parallax.hpp"
#include "Cruise.hpp"
#endif
static void drawRegion(Panes& p,nw::lyt::Pane* bg){
    auto& g=land(world);
    auto& r=record();
#if TWIN_CAMERA
    bool inspecting=overhead;
    bool event=false;
#if TWIN_UNLOCKS
    event=reveal.visible();
#endif
#if TWIN_FRIENDS
    event=event||friend_intro::active()||friends::region;
#endif
    auto& lens=framing::lens;
    int zoomOnJump=enterDelay;
#if TWIN_GRASSLAND
    const int entry=grassland::entryTick();
    if(entry>=0)zoomOnJump=0;
#endif
    const unsigned flags=(r.flags[0][Tower]&3?1:0)|(r.flags[0][Castle]&3?2:0);
    lens.update(mapFrames,world,g.width,g.height,trip.active,trip.direction==1?trip.facing:0,event,inspecting,zoomOnJump,focus,flags);
#if TWIN_MAP_ARRIVAL
    if(world==1&&(arrival::state.live||arrival::chase.live)){
        const auto view=arrival::chase.live?arrival::chase.camera():arrival::state.camera();
#if TWIN_GRASSLAND
        lens.zoom=framing::Lens::islandZoom;
#else
        lens.zoom=1.235f;
#endif
        lens.x=view.center-200.f/lens.zoom;lens.y=view.top;
    }
#endif
    p.scale=lens.zoom;p.left=lens.x-viewX;p.top=lens.y-viewY;
#if TWIN_GRASSLAND
    if(world==1){
        float taper=entry>=0?1.f-grassland::ease(entry/18.f):1.f;
        p.aspect=1.f+(framing::Lens::islandHeight/framing::Lens::islandZoom-1.f)*taper;
        grassland::frameDoor(p,entry);
    }
#endif
#endif
#if TWIN_LANDSCAPES
    const bool detail=landscape::show(p,world,viewX,viewY);
#if TWIN_GRASSLAND
    if(world==1){
        grassland::horizon(p,viewX,viewY,mapFrames,detail);
        grassland::cruise(p,(flags&2)!=0,mapFrames);
    }
#endif
    if(detail)p.show(bg,false);
    else
#endif
    p.move(bg,-viewX,-viewY,g.width,g.height);
#if TWIN_SCENERY_MOTION
    ripples::paint(p,world,viewX,viewY,mapFrames);
#endif
#if TWIN_ROUTE_EVENTS
    if(world==1){
#if TWIN_UNLOCKS
        int progress=reveal.visible()?int(reveal.tick)-14:54;
#else
        int progress=mapFrames<132?int(mapFrames)-78:54;
#endif
        route_events::drawRoads(p,progress);
#if !TWIN_HINT_THEATER
        auto& peach=route_events::castle[0];
        route_events::spot(p,p.l->getPane("WiyPeach"),peach.u-viewX,peach.v-viewY,2,20);
#endif
    }
    route_events::draw(p);
#if TWIN_MAP_GROWTH
    growth::draw(p);
#endif
#endif
#if TWIN_VINE_EVENTS
    vine_events::draw(p);
#endif
    drawEvents(p);
#if TWIN_FRIENDS
    friends::drawMap(p);
#endif
#if TWIN_UNLOCKS
    drawUnlock(p);
#endif
#if !TWIN_MAP_HUD
    int flags=0;
#endif
    for(int i=0;i<g.count;++i){
        const Stop& s=stop(g,i);
        int x=s.x-viewX,y=s.y-viewY;
        auto* dot=p.numbered("WiySpot",i);
#if TWIN_SWITCH_EVENTS
        if(world==3&&s.id==Switch){p.show(dot,false);continue;}
        if(world==3&&s.id==4)y+=switch_press::stopOffset();
#endif
        if(x<-12||y<-12||x>412||y>252){p.show(dot,false);continue;}
        bool open=unlocked(r,world,s.id);
        int done=r.flags[world-1][courseOf(s.id)]&3;
        int color=!open?0:s.id==Switch?(redOn()?4:1):!s.id?3:done&2?4:done?2:1;
#if TWIN_HINT_THEATER
        if(world==1&&s.id==46)color=2;
#endif
        int z=(house(s.id)||courseOf(s.id)==Castle||s.id==Tower||s.id==Canon||s.id==Ghost||s.id==Ship)?15:20;
#if TWIN_UNLOCKS
        if(reveal.visible()&&reveal.target(i)){
            if(reveal.tick<68)color=0;
            else if(reveal.tick<88)z+=int((reveal.tick-68)*(88-reveal.tick))/10;
        }
#endif
#if TWIN_ROUTE_EVENTS
        if(world==1){
            // Ordinary courses and optional landmarks have equally legible
            // markers in the original. Preserve the destination pop animation.
            route_events::spot(p,dot,x,y,color,z+(z<20?5:0));
            continue;
        }
#endif
#if TWIN_MAP_HUD
        meters::road(p,dot,x,y,color,z);
#else
        p.blit(dot,x-z/2,y-z/3,24*color,118,24,24,z,z*2/3);
        if(done&&flags<4)p.blit(p.numbered("WiyFlag",flags++),x+5,y-20,30,146,22,21,16,17);
#endif
    }
#if !TWIN_MAP_HUD
    for(;flags<4;++flags)p.show(p.numbered("WiyFlag",flags),false);
#endif
    int x=trip.x-viewX,y=trip.y-viewY;
#if TWIN_SWITCH_EVENTS
    if(world==3)y-=switch_press::lift(trip.x,trip.y);
#endif
    int high=trip.rise;
    bool free=!trip.active&&!enterDelay;
#if TWIN_FRIENDS
    free=free&&!friend_intro::active();
#endif
#if TWIN_UNLOCKS
    if(reveal.visible()){
        free=false;high+=reveal.arc();
        if(reveal.launch())x+=(reveal.tick-28)*3;
    }
#endif
#if TWIN_GRASSLAND
    if(entry>=0)free=false;
    else
#endif
    if(enterDelay)high+=(18-enterDelay)*int(enterDelay)/3;
#if !TWIN_HERO_MOTION
    if(high<50)p.blit(p.l->getPane("WiyShadow"),x-14,y-5,0,146,28,10);
    else p.show("WiyShadow",false);
#endif
#if TWIN_MAP_ARRIVAL
    if(world==1)arrival::draw(p,(r.flags[0][Tower]&3)!=0,mapFrames);
    if(arrival::state.live){
        free=false;
        arrival::party(p);
    }else
#endif
    drawParty(p,x,y,high);
#if TWIN_TRANSIT && TWIN_ROUTE_EVENTS
    transit::overpass(p);
#endif
#if !TWIN_MAP_HUD
    auto* arrow=p.l->getPane("WiyPoint");
    if(free)p.blit(arrow,x-10,y-50-int((mapFrames>>3)&1)*3,216,118,24,24,20,17);
    else p.show(arrow,false);
#endif
#if TWIN_CAMERA
    p.scale=1;p.left=p.top=0;
#if TWIN_GRASSLAND
    p.aspect=1;
#endif
#endif
#if TWIN_MAP_HUD
    meters::draw(p,free);
#if TWIN_GRASSLAND
    if(world==1)meters::survey(p,framing::lens.surveying(),mapFrames);
#endif
#else
    p.blit(p.l->getPane("WiyLevelBg"),5,5,0,177,128,32,117,31);
    digit(p,"WiyLevel",0,14,9,11,23,23);
    digit(p,"WiyLevel",1,37,9,world,18,23);
    digit(p,"WiyLevel",2,53,9,10,14,23);
    legend(p,p.numbered("WiyLevel",3),focus,focus<=8&&focus?77:68,focus<=8&&focus?9:12);
    if(mainCourse(courseOf(focus))){
        for(int i=0;i<3;++i){
            bool got=(r.flags[world-1][courseOf(focus)]&(4<<i))!=0;
            p.blit(p.numbered("WiyLevel",4+i),11+22*i,38,got?144:192,got?118:146,got?24:16,got?24:16,19,19);
        }
    }else for(int i=4;i<7;++i)p.show(p.numbered("WiyLevel",i),false);
    p.blit(p.l->getPane("WiyLivesBg"),298,5,130,177,100,32,97,31);
    p.move(p.l->getPane("WiyFace"),308,7,26,26);
    auto* ps=players();u32 lives=ps?ps->players[0].lifeCount:5;
    digit(p,"WiyLives",0,339,10,(lives/100)%10);
    digit(p,"WiyLives",1,355,10,(lives/10)%10);
    digit(p,"WiyLives",2,371,10,lives%10);
    bool action=focus;
#if TWIN_FRIENDS
    if(!focus&&friends::gift())action=true;
#endif
#if TWIN_COIN_HUNT
    if(hunt::choice.open)action=true;
#endif
    if(action&&free){
        p.blit(p.l->getPane("WiyEnter"),299,204,96,144,94,31);
        p.blit(p.l->getPane("WiyButton"),304,208,192,118,24,24);
    }else {p.show("WiyEnter",false);p.show("WiyButton",false);}
#endif
}
static void mapLayout(Panes& p){
#if TWIN_CINEMA
    if(movie::layout(p))return;
#endif
    auto* root=p.l->layout.rootPane;
    if(p.l->layout.layoutSize.x==400.f){
        if(auto* scene=p.l->getPane("WiyScene")){
            if(world==activeWorld)drawRegion(p,scene);
        }else if(p.l->getPane("N_CursorAll_00"))p.show(root,false);
        return;
    }
    if(p.l->getPane("WiyBoard"))drawBoard(p);
    else if(p.l->getPane("P_CSLine_00")||p.l->getPane("P_CSCircle_00")||p.l->getPane("P_CSCBlack_00")||
        p.l->getPane("P_CSICastle_00")||p.l->getPane("P_CSIconMario_00")||p.l->getPane("P_CSIconLuigi_00")||
        p.l->getPane("P_CSIconTower_00")||p.l->getPane("P_CSSquare_00"))p.show(root,false);
}
