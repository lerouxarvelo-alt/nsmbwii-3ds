#pragma once
// Perspective on the far ridge is shallower than on the island. Each cloud
// uses its own authored depth and the shared 1600-frame wind animation.
namespace grassland {
namespace wind=route_events::rhythm;
static_assert(wind::margin==84,"Wrong W1 detail pages");
static_assert(sizeof wind::beats/sizeof wind::beats[0]==120,"Broken W1 beat");
static_assert(sizeof wind::breeze/sizeof wind::breeze[0]==101,"Broken cloud path");

static void plants(Panes& p,int vx,int vy,unsigned frame,bool ready){
    // Baked from both families of altitude joints. The same picture pool
    // serves the entire island, even when changing direction during a reveal.
    unsigned used=0;
    const auto& pose=wind::beats[frame%120];
    if(ready){
        int cameraX=vx+int(p.left),cameraY=vy+int(p.top);
        for(const auto& c:wind::clusters){
            if(c.x+c.w<=cameraX-2||c.x>=cameraX+402||
               c.y+c.h<=cameraY-2||c.y>=cameraY+242)continue;
            unsigned phase=c.channel?pose.mushrooms:pose.flowers;
            if(!phase||used==wind::visible)continue;
            const auto& tile=wind::poses[c.first+phase-1];
            auto* pane=p.numbered("WiyPlant",used++);
            if(!map_action::share(p,pane,tile.u>>10)){
                p.show(pane,false);
                continue;
            }
            p.blit(pane,c.x-vx,c.y-vy,tile.u&1023,tile.v,tile.w,tile.h,c.w,c.h,1024,512);
        }
    }
    for(;used<wind::visible;++used)p.show(p.numbered("WiyPlant",used),false);
}
static void horizon(Panes& p,int vx,int vy,unsigned frame,bool ready) {
    plants(p,vx,vy,frame,ready);
    auto* sky=p.l->getPane("WiySky");
    float left=p.left;
    float scroll=float(vx)+left;
    float half=200.f/p.scale;
    if(ready){
        // The distant peaks lie about 720 units behind the focus plane.
        // Project about the optical axis to keep them steady on camera cuts.
        // Include overscan beyond the castle. A scaled sky aligned to the
        // left edge exposes native graphics on the opposite side of the pan.
        constexpr float width=888.f;
        const float at=(scroll+half-512.f)*(778.f/1024.f)+width*.5f;
        p.left=framing::clamp(at-half,0.f,width-2.f*half);
        p.move(sky,0,-vy,int(width),128);
    }else p.show(sky,false);
    int count=0;
    if(ready){
        unsigned t=frame%1600, k=t/16;
        int a=wind::breeze[k],b=wind::breeze[k+1];
        float shift=(a*16+(b-a)*int(t&15))*(1.f/256.f);
        for(const auto& c:wind::clouds){
            float x=half+(c.cx*(1.f/16.f)+shift-scroll-half)*float(c.zoom)*(1.f/1024.f)-c.w*.5f;
            if(x+c.w<0 || x>2*half || count>=9)continue;
            auto* cloud=p.numbered("WiyVapor",count++);
            p.left=-x;
            p.move(cloud,0,((c.cy+8)>>4)-vy-c.h/2,c.w,c.h);
        }
    }
    for(;count<9;++count)p.show(p.numbered("WiyVapor",count),false);
    p.left=left;
}
}
