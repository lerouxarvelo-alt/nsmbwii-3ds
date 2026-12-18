// Exercise the production view transforms with only the game state they read.
#include <cassert>
#include <cmath>
#include <initializer_list>
#define TWIN_GRASSLAND 1
#include "Lens.hpp"

enum {Tower=22,Castle=24};
static int world=1,stage,focus,enterDelay,viewX,viewY;
static bool returning,warp;
static int bound(int n,int lo,int hi){return n<lo?lo:n>hi?hi:n;}
struct Trip {int x,y;};
static Trip trip;
struct Panes {float scale,left,top;};
#include "Entrance.hpp"

static bool same(float a,float b){return std::fabs(a-b)<.001f;}
static void approach(int id,Trip marker,float eye,float scale){
    stage=focus=id;
    trip=marker;
    viewX=bound(trip.x-200,0,624);
    viewY=bound(trip.y-139,0,16);
    framing::Lens lens{};
    lens.aim(trip.x,trip.y);
    float last=0;
    for(int i=0;i<=18;i++){
        enterDelay=18-i;
        returning=warp=(i==18);
        lens.update(i+1,1,1024,256,false,0,false,false,enterDelay,id);
        Panes p{lens.zoom,lens.x-viewX,lens.y-viewY};
        assert(grassland::entryTick()==i);
        grassland::frameDoor(p,i);
        assert(p.scale>=last);
        last=p.scale;
        float x=p.left+viewX,y=p.top+viewY;
        assert(x>=-.001f&&x+400/p.scale<=1024.001f);
        assert(y>=-.001f&&y+240/p.scale<=256.001f);
        if(i==18){
            assert(same(p.scale,scale));
            assert(same((trip.x-x)*p.scale,200));
            assert(same((eye-y)*p.scale,140));
        }
    }
    returning=false;
    assert(grassland::entryTick()==-1);
    warp=false;
}

int main(){
    approach(Tower,{476,142},125,1.46f);
    approach(Castle,{890,133},116,1.53f);
    enterDelay=18;
    focus=5;
    assert(grassland::entryTick()==-1);
    stage=5;
    assert(grassland::entryTick()==-1);
    stage=focus=Castle;
    world=2;
    assert(grassland::entryTick()==-1);
    Panes p{1.25f,4,7};
    grassland::frameDoor(p,-1);
    assert(p.scale==1.25f&&p.left==4&&p.top==7);
    for(auto a:{Trip{746,169},Trip{806,92},Trip{818,169},Trip{890,133}}){
        framing::Lens lens{};
        lens.aim(a.x,a.y);
        lens.update(1,1,1024,256,false,0,false,false,0,a.x==890?Castle:0);
        assert(lens.y>=0&&lens.y<=13.001f);
        // Even at the outside right fork, keep the cleared flag on screen.
        assert((15-lens.y)*lens.zoom>2);
    }
}
