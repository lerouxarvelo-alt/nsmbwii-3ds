#pragma once
// All frames share texture space with the walking cycle. The generated
// rectangles are in world coordinates so each actor follows map scrolling.
namespace map_motion {
static int bridgeMask(int frame) {
    // Keep the beginning of the reveal available for the camera.
    if(frame<10)return 240;
    const int t=(frame-10)*encounters::bridgeTime/92;
    int h=240;
    for(auto& plank:encounters::planks){
        if(t<plank.x)break;
        h=plank.y;
    }
    return h;
}
static void frame(Panes& p,nw::lyt::Pane* pane,const encounters::Area& slot,
                  int u,int v,int w,int h,int dx=0,int dy=0) {
    int x=slot.x-viewX+dx,y=slot.y-viewY+dy;
    if(!slot.width||x>=400||y>=240||x+slot.width<=0||y+slot.height<=0){p.show(pane,false);return;}
    p.blit(pane,x,y,u,v,w,h,slot.width,slot.height,256,512);
}
static void ship(Panes& p) {
    const auto& slot=encounters::places[(world-1)*3+2];
    auto* picture=p.l->getPane("WiyAirship");
    if(!slot.width){p.show(picture,false);return;}
    // The ship swoops in when the connecting path opens. Continue its
    // isolated float cycle after docking or on a normal map reload.
    const int i=indexOf(land(world),Ship);
    int lift=0;
    if(reveal.visible()&&i>=0&&reveal.target(unsigned(i))){
        const int n=bound(92-reveal.tick,0,78);
        lift=n*n/25;
    }
    int cycle=mapFrames%270;
    int pose=(cycle+33)*4/270;
    int bob=cycle<135?cycle:270-cycle;
    frame(p,picture,slot,1+64*(pose%4),449,62,46,lift/2,2-bob/28-lift);
}
static bool structure(Panes& p,int i,bool cleared) {
    const int id=i?Castle:Tower;
    const auto& slot=encounters::places[(world-1)*3+i];
    auto* door=p.numbered("WiyDoor",i);
    auto* raised=p.numbered("WiyRaise",i);
    bool growing=cleared&&reveal.visible()&&reveal.origin==id&&reveal.tick<35;
    if(enterDelay&&stage==id){
        int t=18-enterDelay;
        int n=t<4?0:t<8?1:t<13?2:3;
        frame(p,door,slot,(i?1:113)+28*n,497,26,14);
    }else p.show(door,false);
    auto& pole=encounters::banners[2*(world-1)+i];
    if(!growing||pole.x<0){p.show(raised,false);return false;}
    if(reveal.tick<5){p.show(raised,false);return true;}
    int n=reveal.tick<11?0:reveal.tick<19?1:reveal.tick<26?2:3;
    p.blit(raised,pole.x-viewX-5,pole.y-viewY-27,129+32*n,417,30,30,30,30,256,512);
    return true;
}
}
