// Exercise both grips through the map's regular avatar draw path.
#include <cassert>
#include <cstdio>
#include <cstring>

#define TWIN_CLIMB 1
namespace campaign {
static unsigned world,mapFrames;
static int enterDelay,danger;
static struct Trip {bool active;int direction,frame,steps,facing,x,y;} trip;
#if TWIN_UNLOCKS
static struct Reveal {
    int tick;
    bool visible()const{return false;}
    bool launch()const{return false;}
} reveal;
#endif
struct Panes {
    struct Pane {bool visible;int x,y,u,v,w,h,dw,dh;} hero,shadow;
    Panes* l=this;
    Pane* getPane(const char* name){
        if(!std::strcmp(name,"WiyMario"))return &hero;
        assert(!std::strcmp(name,"WiyShadow"));
        return &shadow;
    }
    void show(const char* name,bool visible){getPane(name)->visible=visible;}
    void blit(Pane* a,int x,int y,int u,int v,int w,int h,int dw,int dh,int W=256,int H=256){
        assert(w&&h>0&&dw>0&&dh>0);
        assert(u>=(w<0?-w:0)&&u+w<=W&&v+h<=H&&W==256);
        if(a==&hero)assert(H==512&&v+h<448);
        *a={true,x,y,u,v,w,h,dw,dh};
    }
};
#include "HeroMotion.hpp"

static void test(){
    using namespace hero_motion;
    using namespace hero_motion::climbing;
    int n=0,mirrors=0;
    for(const auto& a:rungs){
        world=a.region;
        assert(!segment(world+1,a.x,(a.top+a.bottom)/2));
        for(int dir=0;dir<=2;dir+=2){
            for(int form=0;form<6;++form)for(int size=0;size<=1;++size){
                const auto& c=grips[a.vine*6+form];
                for(int j=0;j<=a.bottom-a.top;++j){
                    trip={true,dir,j,a.bottom-a.top,1,a.x,dir==2?a.bottom-j:a.top+j};
                    Panes p{};
                    p.shadow.visible=true;
                    draw(p,200,136,j&1,form,size);
                    const auto& b=p.hero;
                    assert(!p.shadow.visible&&b.visible&&b.v==c.v&&b.h==c.sh);
                    bool left=b.w<0;
                    assert(b.u==c.u+(left?c.sw:0)&&b.w==(left?-c.sw:c.sw));
                    assert(b.dw==(c.w+size)/(1+size)&&b.dh==(c.h+size)/(1+size));
                    assert(b.x==200+(left?-c.dx/(size+1)-b.dw:c.dx/(size+1)));
                    assert(b.y==136+c.dy/(size+1));
                    ++n;
                    mirrors+=left;
                }
            }
        }
        for(int state=0;state<6;++state){
            trip={state!=1,state==2?1:2,2,12,1,a.x+(state==5),(a.top+a.bottom)/2};
            enterDelay=state==3;
            danger=state==4;
            Panes p{};
            draw(p,200,136,state?0:8,5,false);
            assert(p.hero.visible&&p.shadow.visible);
            enterDelay=danger=0;
        }
    }
    assert(mirrors>n/3&&mirrors<2*n/3);
    std::printf("%d successful climbing draws with %d mirrored poses\n",n,mirrors);
}
}
int main(){campaign::test();}
