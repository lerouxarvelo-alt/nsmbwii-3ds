// Run once with TWIN_UNLOCKS=0 and once with TWIN_UNLOCKS=1.
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
namespace campaign {
static unsigned mapFrames;
static int viewX=624,viewY=30;
static bool active;
static bool redOn(){return active;}
struct Panes {
    struct Pane { bool shown; } stop,button;
    Panes* l=this;
    Pane* getPane(const char* name){
        assert(!std::strcmp(name,"WiySwitch"));
        return &button;
    }
    static void show(Pane* pane,bool value){ pane->shown=value; }
    static void blit(Pane* pane,int x,int y,int u,int v,int w,int h,int dw,int dh,int W,int H){
        assert(x+w>0&&y+h>0&&x<400&&y<240);
        assert(W==128&&H==256&&u>=0&&v>=0&&u+w<=W&&v+h<=H);
        assert(w==40&&h==32&&dw==w&&dh==h);
        pane->shown=true;
    }
};
#include "SwitchPress.hpp"

static void test(){
    using namespace switch_press;
    mapFrames=65;
    reset();
    assert(stopOffset()==0&&lift(981,167)==19);
    for(bool target:{true,false}){
        const int before=lift(981,167);
        active=target;
        begin();
        assert(lift(981,167)==before);
        int peak=0;
        for(int i=0;i<65;++i,++mapFrames){
            int age=i-(TWIN_UNLOCKS?16:0);
            if(age<0)age=0;
            if(age>31)age=31;
            assert(tick()==unsigned(age));
            int up=-stopOffset();
            if(up>peak)peak=up;
            assert(!lift(824,190));
            assert(lift(981,167)>=7&&lift(981,167)<=19);
            Panes p{};
            draw(p,&p.stop);
            assert(p.stop.shown&&p.button.shown);
        }
        assert(peak==5&&!stopOffset()&&lift(981,167)==(target?7:19));
        reset();
        assert(!stopOffset()&&button()==(target?2u:0u));
    }
    viewX=0;viewY=0;
    Panes p{};
    draw(p,&p.stop);
    assert(!p.stop.shown&&!p.button.shown);
    std::printf("Both switch directions passed, TWIN_UNLOCKS=%d\n",TWIN_UNLOCKS);
}
}
int main(){ campaign::test(); }
