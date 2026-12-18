#pragma once
namespace arrival {
static void draw(Panes& p,bool cleared,unsigned clock){
    const Actor ship=state.ship();
    TowerChase::Frame pose={state.larry(cleared,clock),1.f};
    if(chase.live)pose=chase.pose();
    else if(!cleared&&stage==Tower&&enterDelay)pose=TowerChase::entry(18-enterDelay);
    auto boss=pose.actor;
#if TWIN_GRASSLAND
    // Offset the two roof contacts, tapering to zero at the ship and at
    // the intermediate stops. The jump timing and tracking camera stay put.
    if(boss.visible){
        float tower=boss.x<476?float(boss.x-434)/42.f:float(602-boss.x)/126.f;
        float castle=float(boss.x-818)/72.f;
        if(tower>0)boss.y-=pixel(tower*route_events::towerLift);
        if(castle>0)boss.y-=pixel(castle*route_events::castleLift);
    }
#endif
    int side=pixel(30.f*pose.size);
    if(side>0&&boss.visible&&boss.x>viewX-24&&boss.x<viewX+424){
        int n=boss.index;
        p.blit(p.l->getPane("WiyLarry"),boss.x-viewX-side/2,boss.y-viewY-pixel(26.f*pose.size),
               32*(n%4),32*(n/4),32,32,side,side,128,64);
    }else p.show("WiyLarry",false);
    if(ship.visible)
        p.blit(p.l->getPane("WiyArrival"),ship.x-viewX-32,ship.y-viewY-24,
               84*ship.index,0,84,64,64,49,256,64);
    else p.show("WiyArrival",false);
}
static void party(Panes& p){
    const Hero h=state.player();
    if(!h.visible){
        p.show("WiyMario",false);
        p.show("WiyShadow",false);
        p.show("WiyPlayer",false);
        return;
    }
    int x=h.x-viewX,y=h.y-viewY;
    // On a skip near the start the castle is already visible. Bring Mario
    // out at the marker instead of popping him into the middle of the path.
    const float z=p.scale,l=p.left,t=p.top;
    if(h.scale<1.f){
        p.scale*=h.scale;
        p.left=x-(x-l)/h.scale;p.top=y-(y-t)/h.scale;
    }
    drawParty(p,x,y,0);
    p.scale=z;p.left=l;p.top=t;
}
}
