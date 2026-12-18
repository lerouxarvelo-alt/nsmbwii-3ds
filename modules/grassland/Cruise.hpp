#pragma once
namespace grassland {
static void cruise(Panes& p,bool cleared,unsigned frame){
    auto* rear=p.l->getPane("WiyAft");
    auto* front=p.l->getPane("WiyBow");
    auto* shadow=p.l->getPane("WiyWake");
    const auto ship=fleet_motion::pose(frame,cleared,fleet_motion::sendoff);
    float depth=1.f-(.8788171f*ship.z+.4771588f*ship.y)/1850.f;
    float cx=188.f+.3f*ship.x-viewX;
    float cy=169.f+.3f*(.4771588f*ship.z-.8788171f*ship.y)/depth-viewY;
    auto* pane=ship.near?front:rear;
    // The near and far panes straddle the island itself. The original
    // alpha edge of the castle roof masks the rear half of the flight.
    if(!ship.visible||cx-p.left< -57.f||(cx-p.left)*p.scale>475.f||
       !actor_detail::fleet.bind(p,pane)){
        p.show(front,false);p.show(rear,false);p.show(shadow,false);
        return;
    }
    p.show(ship.near?rear:front,false);
    bool flip=ship.yaw>32768;
    unsigned turn=flip?65536-ship.yaw:ship.yaw;
    unsigned phase=(frame/3)%2;
    int index=2*int((turn*23+16384)/32768)+phase;
    int u=index%6*84,v=index/6*64;
    int w=int(84.f/depth+.5f),h=int(59.f/depth+.5f);
    // Keep the root anchored at (42,40), preserving the subpixel path.
    float left=p.left,top=p.top;
    p.left=left-cx;
    if(ship.near&&ship.x<=2500.f){
        p.top=top-(169.f+.3f*(.4771588f*ship.z-.8788171f*76.5f)-viewY);
        p.blit(shadow,-21,-5,0,146,28,10,42,11);
    }else p.show(shadow,false);
    p.top=top-cy;
    p.blit(pane,-w/2,-(h*40+32)/64,flip?u+84:u,v,flip?-84:84,64,w,h,512,512);
    p.left=left;p.top=top;
}
}
