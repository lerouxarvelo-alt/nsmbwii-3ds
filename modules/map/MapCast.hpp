#pragma once
#if TWIN_GRASSLAND
#include "Entrance.hpp"
#endif
#if TWIN_MAP_MOTION
#include "Props.hpp"
#if TWIN_MAP_ACTION
#include "MapAction.hpp"
#endif
#endif
static void eventFrame(Panes& p,nw::lyt::Pane* picture,int x,int y,int index,bool mirror=false,int size=30) {
    if(x+size<0||x>400||y+size<0||y>240){p.show(picture,false);return;}
    int u=1+32*(index%4),v=1+32*(index/4);
    p.blit(picture,x,y,u+(mirror?30:0),v,mirror?-30:30,30,size,size,128,128);
}
static void drawEvents(Panes& p){
    const auto& r=record();
    auto* patch=p.l->getPane("WiyPatch");
    bool showBlocks=redOn(),showBridge=(r.flags[7][Ship]&Normal);
#if TWIN_UNLOCKS
    if(reveal.style==opening::Reveal::SwitchPress&&reveal.tick<14)showBlocks=!showBlocks;
#if !TWIN_MAP_MOTION
    if(world==8&&reveal.origin==Ship&&reveal.visible()&&reveal.tick<45)showBridge=false;
#endif
#endif
#if TWIN_SWITCH_EVENTS
    (void)showBlocks;
    if(world==3)switch_press::draw(p,patch);
#else
    if(world==3&&!showBlocks)p.blit(patch,800-viewX,176-viewY,0,0,48,40,48,40,64,64);
#endif
    else if(world==8) {
        int height=showBridge?0:240;
#if TWIN_MAP_MOTION
        if(showBridge&&reveal.origin==Ship&&reveal.visible())height=map_motion::bridgeMask(reveal.tick);
#endif
        if(height)p.blit(patch,168-viewX,232-viewY,0,0,104,height,104,height,128,256);
        else p.show(patch,false);
    }
    else p.show(patch,false);
    if(!TWIN_EVENTS)return;
#if TWIN_MAP_MOTION
    map_motion::ship(p);
#if TWIN_MAP_ACTION
    map_action::landmark(p);
#endif
#endif
    const unsigned n=mapFrames/4;
    // Ambient layer sits behind the player, stop markers, and the status bar.
    for(int i=0;i<4;++i){
#if TWIN_GRASSLAND
        if(world==1)break;
#endif
        auto* b=p.numbered("WiyAir",i);
        int x=((n/2+191*i+30+int(world)*133+900-viewX/2)%460)-30;
        int y=(63*i+250-viewY/4+n/11)%235;
        if(world==3||world==8){
            y=int((n+71*i+268)%268)-24;
            if(world==8)y=214-y;
        }
        if(world==4){x=60+109*i;y=171+int((n/24+i)%3)*13;}
        bool cloud=world==1||world==6||world==7;
        if(cloud&&i>1)p.show(b,false);
        else eventFrame(p,b,x,y,12+(i+n/6)%4,false,cloud?42:23);
    }
    for(int i=0;i<2;++i){
#if TWIN_MAP_ACTION
        map_action::structure(p,i,(r.flags[world-1][i?Castle:Tower]&3)!=0);
#else
        const auto& flag=encounters::banners[2*(world-1)+i];
        auto* b=p.numbered("WiyBanner",i);
        bool fly=(r.flags[world-1][i?Castle:Tower]&3)!=0;
#if TWIN_MAP_MOTION
        if(map_motion::structure(p,i,fly))fly=false;
#endif
        if(flag.x<0||!fly)p.show(b,false);
        else eventFrame(p,b,flag.x-viewX-5,flag.y-viewY-27,8+int(mapFrames/7)%4);
#endif
    }
}
#if TWIN_HERO_MOTION
#include "HeroMotion.hpp"
#endif
static void drawParty(Panes& p,int x,int y,int height){
#if TWIN_MAP_ACTION
    map_action::patrols(p,x,y);
#else
    if(TWIN_EVENTS)for(int i=0;i<4;++i){
        auto* b=p.numbered("WiyPrize",i);
        const auto& a=patrol.people[i];
        if(a.visible)eventFrame(p,b,a.x-15-viewX,a.y-27-viewY,a.cell,a.left);
        else p.show(b,false);
    }
#endif
    const auto* ps=players();
    auto& r=record();
    int power=ps?int(ps->players[0].powerup):r.ordinary;
    int form=power==2?2+(customSuit(r.costume)?int(r.costume):0):power&&power!=3?1:0;
#if TWIN_HERO_MOTION
#if TWIN_GRASSLAND
    auto scale=p.scale,left=p.left,top=p.top;
#endif
    hero_motion::draw(p,x,y,height,form,power==3);
#if TWIN_GRASSLAND
    p.scale=scale;p.left=left;p.top=top;
#endif
#else
    int size=power==3?20:40;
    bool walking=trip.active;
    int index=form*18;
    int mode=walking?trip.direction:0;
    int step=(mapFrames/5)%4;
    int jump=enterDelay||danger||height>2;
#if TWIN_UNLOCKS
    if(reveal.launch()){
        mode=1;
        if(height>320){
            p.show("WiyMario",false);p.show("WiyBubble",false);return;
        }
    }
#endif
    if(mode==1)index+=jump?12:(8+step);
    else if(mode==2)index+=jump?17:15+step/2;
    else index+=jump?5:walking?(1+step):0;
    bool left=mode==1&&trip.facing<0;
    int u=1+32*(index%8),v=1+32*(index/8);
    if(!walking&&!jump)height+=int((mapFrames/42)&1);
    p.blit(p.l->getPane("WiyMario"),x-size/2,y-size*9/10-height,u+(left?30:0),v,left?-30:30,30,size,size,256,512);
#endif
    auto* mark=p.l->getPane("WiyBubble");
#if TWIN_MAP_ACTION
    if(danger){
        const int age=bound(38-danger,0,12);
        const int size=age<4?13+age*3:age<8?25-(age-4)*2:19;
        p.blit(mark,x-size/2,y-height-41-size,56,146,16,16,size,size);
    }
#else
    if(danger)p.blit(mark,x-15,y-70,56,146,16,16,30,30);
#endif
    else p.show(mark,false);
}
