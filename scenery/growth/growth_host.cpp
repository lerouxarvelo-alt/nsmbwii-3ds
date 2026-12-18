// Build with GrowthData.inc on the include path.
#include <cassert>
#include <cstdio>
#include <cstring>
namespace campaign {
struct Record { unsigned char flags[9][48]; };
static Record status;
static Record& record(){return status;}
static unsigned mapFrames,world;
static int viewX,viewY;
namespace route_events {static unsigned pendingWorld,pendingStage,newExits;}
struct Panes {
    struct Pane {bool drawn;int w,h; } slots[5];
    int count;
    Pane* numbered(const char* name,int index){
        assert(!std::strcmp(name,world==6?"WiyPipe":"WiyStem"));
        assert(index==count++&&index<(world==6?5:(TWIN_SKY_GATE?3:2)));
        return &slots[index];
    }
    void show(Pane* b,bool visible){b->drawn=visible;}
    void blit(Pane* b,int x,int y,int u,int v,int w,int h,int dw,int dh,int W,int H){
        assert(x<400&&x+w>0&&y<240&&y+h>0);
        assert(W==128&&H==(world==6?64:128));
        assert(u>0&&v>0&&w>0&&h>0&&u+w<W&&v+h<H);
        assert(w==dw&&h==dh);
        *b={true,w,h};
    }
};
#include "MapGrowth.hpp"
static void test(){
    using namespace growth;
    int frames=0;
    for(world=1;world<=9;++world){
        Panes idle{};
        draw(idle);
        assert(idle.count==(world==6?5:world==7?stemCount:0));
        for(auto& b:idle.slots)assert(!b.drawn);
    }
    for(world=6;world<=7;++world){
        for(int i=0;i<(world==6?5:(TWIN_SKY_GATE?3:2));++i){
            int stage=world==6?pipes[i].stage:anchors[i].stage;
            int gate=world==6?1:anchors[i].gate;
            viewX=(world==6?pipes[i].x:anchors[i].x)-150;
            viewY=(world==6?pipes[i].y:anchors[i].y)-120;
            route_events::pendingWorld=world;
            route_events::pendingStage=stage;
            route_events::newExits=gate;
            auto& flags=status.flags[world-1][stage];
            flags=3^gate;
            Panes other{};
            draw(other);
            assert(!other.slots[i].drawn);
            flags|=gate;
            int prior=0;
            for(mapFrames=0;mapFrames<=360;++mapFrames){
                Panes p{};
                draw(p);
                ++frames;
                auto& b=p.slots[i];
                int start=64+(world==6?pipes[i].delay:2);
                assert(b.drawn==(int(mapFrames)>=start));
                if(world==6&&b.drawn){
                    int extent=pipes[i].direction==1?b.h:b.w;
                    assert(extent>=prior);
                    prior=extent;
                }
            }
            route_events::pendingWorld=0;
            mapFrames=0;
            Panes after{};
            draw(after);
            auto& b=after.slots[i];
            assert(b.drawn);
            if(world==6)assert(b.w==pipes[i].w&&b.h==pipes[i].h);
            else assert(b.h>=48);
            flags=0;
        }
    }
    std::printf("%d frames verified for five pipe and %d vine segments\n",frames,stemCount);
}
}
int main(){campaign::test();}
