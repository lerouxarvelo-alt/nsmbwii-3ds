#pragma once
// World 3 requires the map clock and redOn(). The independent timing path
// keeps the physical switch working without the optional route reveal.
namespace switch_press {
#include "SwitchData.inc"
static unsigned started;
static void reset(){ started=0; }
static void begin(){
#if TWIN_UNLOCKS
    // The existing switch hop starts immediately. Compress on the descent.
    started=mapFrames+16;
#else
    started=mapFrames;
#endif
}
static unsigned tick(){
    if(!started)return 31;
    if(mapFrames<=started)return 0;
    unsigned t=mapFrames-started;
    return t<31?t:31;
}
static int stopOffset(){ return stopHeights[tick()]; }
static unsigned button(){
    unsigned t=tick();
    if(t>2)t=2;
    return redOn()?t:2-t;
}
static int lift(int x,int y){
    int dx=x-981,dy=y-167;
    if(dx<0)dx=-dx;
    if(dy<0)dy=-dy;
    int distance=dx>dy?dx:dy;
    if(distance>=22)return 0;
    int height=19-6*int(button());
    return ((22-distance)*height+11)/22;
}
template<class T>
static void cell(Panes& p,T* b,int x,int y,unsigned frame){
    x-=viewX;y-=viewY;
    if(x+40<=0||y+32<=0||x>=400||y>=240){
        p.show(b,false);
        return;
    }
    p.blit(b,x,y,40*(frame%3),32*(frame/3),40,32,40,32,128,256);
}
template<class T>
static void draw(Panes& p,T* patch){
    cell(p,patch,808,176,(redOn()?onCells:offCells)[tick()]);
    cell(p,p.l->getPane("WiySwitch"),964,144,buttonCells[button()]);
}
}
