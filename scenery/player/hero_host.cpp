// Simulate the same crop, anchor and shadow calculations used by the ARM build.
#include <cassert>
#include <cstdio>
#include <cstring>

namespace campaign {
static unsigned mapFrames;
static int enterDelay,danger;
static struct Trip { bool active; int direction,frame,steps,facing; } trip;
#if TWIN_UNLOCKS
static struct Reveal {
    int tick;
    bool active,cannon;
    bool visible()const {return active;}
    bool launch()const {return active&&cannon&&tick>=28;}
} reveal;
#endif
struct Panes {
    struct Pane { bool shown; int x,y,u,v,w,h,dw,dh; } actor,shadow;
    Panes* l=this;
    Pane* getPane(const char* name){
        if(!std::strcmp(name,"WiyShadow"))return &shadow;
        assert(!std::strcmp(name,"WiyMario"));
        return &actor;
    }
    void show(const char* name,bool visible){getPane(name)->shown=visible;}
    void blit(Pane* pane,int x,int y,int u,int v,int w,int h,int dw,int dh,int W=256,int H=256){
        assert(W==256&&dw>0&&dh>0&&w!=0&&h>0);
        assert(u>=0&&u<=W&&v>=0&&u+w>=0&&u+w<=W&&v+h<=H);
        if(pane==&actor){
            assert(H==512 && v+h<416);
        }else assert(pane==&shadow&&H==256);
        *pane={true,x,y,u,v,w,h,dw,dh};
    }
};
#include "HeroMotion.hpp"

static void verify(){
    using namespace hero_motion;
    bool seen[120]={};
    unsigned calls=0;
    for(int form=0;form<6;++form)for(int size=0;size<2;++size){
        const bool mini=size==1;
        for(int dir=0;dir<3;++dir)for(int state=0;state<3;++state){
            for(mapFrames=0;mapFrames<84;++mapFrames){
                int tick=mapFrames%20;
                trip={state>0,dir,tick,20,1};
                int rise=state==2?3+tick*(20-tick)/10:0;
                int index=20*form+pose(mapFrames,dir,trip.active,rise>0,tick>=10,form);
                assert(index>=20*form&&index<20*form+20);
                seen[index]=true;
                const Cell& c=cells[index];
                Panes p{};
                draw(p,112,183,rise,form,mini);
                ++calls;
                auto& a=p.actor;
                assert(a.shown&&a.u==c.u&&a.v==c.v&&a.w==c.w&&a.h==c.h);
                assert(a.x==112+c.dx/(1+size)&&a.y==183-rise+c.dy/(1+size));
                assert(a.dw==(c.w+size)/(1+size)&&a.dh==(c.h+size)/(1+size));
                assert(p.shadow.shown&&p.shadow.x+p.shadow.dw/2==112&&p.shadow.y+p.shadow.dh/2==183);
                if(dir==1&&trip.active){
                    Panes b{};
                    trip.facing=-1;
                    draw(b,112,183,rise,form,mini);
                    ++calls;
                    assert(b.actor.w==-a.w&&b.actor.x+a.x+a.dw==224);
                    assert(b.actor.u==a.u+a.w&&b.actor.y==a.y);
                }
            }
        }
    }
    for(bool used:seen)assert(used);
    trip={};
    for(enterDelay=18;enterDelay>0;--enterDelay){
        int h=(18-enterDelay)*enterDelay/3;
        Panes p{};
        draw(p,300,168,h,5,false);
        ++calls;
        assert(p.actor.shown&&p.shadow.shown);
        assert(p.shadow.y+p.shadow.dh/2==168);
        assert(p.actor.u==cells[106+(enterDelay<=9)].u);
    }
#if TWIN_UNLOCKS
    reveal.active=reveal.cannon=true;
    for(reveal.tick=28;reveal.tick<=100;++reveal.tick){
        int h=10+(reveal.tick-28)*6;
        Panes p{};
        draw(p,30,100,h,2,false);
        ++calls;
        assert(p.actor.shown==(h<=320)&&p.shadow.shown==(h<50));
        if(h<=320)assert(p.actor.u==cells[52].u&&p.actor.v==cells[52].v);
    }
#endif
    std::printf("TWIN_UNLOCKS=%d, 120 frame positions, %u map draws\n",TWIN_UNLOCKS,calls);
}
}
int main(){campaign::verify();}
