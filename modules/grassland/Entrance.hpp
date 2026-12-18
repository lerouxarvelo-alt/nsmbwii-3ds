#pragma once
// Both roofs and both thresholds share the map projection. The last pose
// must survive the native iris, even after enterDelay has dropped to zero.
namespace grassland {
static int entryTick(){
    if(world!=1||stage!=focus||(stage!=Tower&&stage!=Castle))return -1;
    return enterDelay?bound(18-int(enterDelay),0,18):returning&&warp?18:-1;
}
static float ease(float v){return v<=0?0:v>=1?1:v*v*(3.f-2.f*v);}
static void frameDoor(Panes& p,int time){
    if(time<0)return;
    // The castle is close to the right edge. Zoom far enough to put the
    // doorway at the exact centre of the Gold iris without exposing a seam.
    float t=ease(time/18.f);
    const float goal=stage==Castle?1.53f:1.46f;
    // Gold's iris closes twenty pixels below the geometric centre.
    const float eye=(stage==Castle?116.f:125.f)-20.f/goal;
    float dx=p.left+viewX+200.f/p.scale;
    float dy=p.top+viewY+120.f/p.scale;
    p.scale+=(goal-p.scale)*t;
    p.left=dx+(trip.x-dx)*t-200.f/p.scale-viewX;
    p.top=dy+(eye-dy)*t-120.f/p.scale-viewY;
}
}
