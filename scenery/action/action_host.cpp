// Host replay for a generated map. Uses the ship, encounter and fortress
// runtime headers from the selected feature pack without an emulator.
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <set>
#include <utility>

#define TWIN_EVENTS 1
using u8=unsigned char;
using u16=unsigned short;
static int bound(int value,int low,int high){return std::clamp(value,low,high);}
static int absInt(int a){return a<0?-a:a;}
static bool mainCourse(int s){return s>0&&s<=24;}
struct Record {u8 flags[9][48]={},events[64]={};};
struct Trip {int x=0,y=0,rise=0;bool active=false;};
#include "../../modules/events/MapEvents.hpp"

constexpr int Tower=22,Castle=24,Ship=32;
static unsigned mapFrames;
static int world,stage,ripple,danger,viewX,viewY,enterDelay;
static Record save;
static Record& record(){return save;}
static Trip trip;
static encounters::Scene patrol;
static struct {
    int origin=-1,tick=0;
    bool visible()const{return origin>0&&tick<110;}
    bool target(unsigned)const{return false;}
}reveal;
static int land(int w){return w;}
static int indexOf(int,int){return -1;}

namespace nw {namespace lyt {
struct TexMap {
    unsigned u32Format=12,width=8,height=8,realWidth=8,realHeight=8,u32WidthHeight=0;
    void* physicalAddress=nullptr;
};
struct Material {void* mem;};
struct Pane {
    bool touched=false,visible=false;
    int u=0,v=0,w=0,h=0,tw=0,th=0;
    Material* material=nullptr;
};
using Picture=Pane;
}}
using nw::lyt::Pane;
struct Panes {
    Pane doors[2],poles[2],banners[2],actors[4],ship;
    Pane pages[2];
    nw::lyt::TexMap textures[4];
    nw::lyt::Material materials[4];
    void begin(){}
    Panes* l=this;
    Pane* getPane(const char*){return &ship;}
    Pane* numbered(const char* name,int n){
        if(!std::strcmp(name,"WiyPrize")){assert((unsigned)n<4);return &actors[n];}
        assert((unsigned)n<2);
        if(!std::strcmp(name,"WiyLocal"))return &pages[n];
        if(!std::strcmp(name,"WiyDoor"))return &doors[n];
        if(!std::strcmp(name,"WiyRaise"))return &poles[n];
        assert(!std::strcmp(name,"WiyBanner"));return &banners[n];
    }
    void show(Pane* b,bool value){b->touched=true;b->visible=value;}
    void blit(Pane* b,int,int,int u,int v,int w,int h,int dw,int dh,int tw,int th){
        assert(u>=0&&u<=tw&&u+w>=0&&u+w<=tw&&v>=0&&v+h<=th);
        assert(dw>0&&dh>0&&w&&h>0&&tw>0&&th>0);
        *b={true,true,u,v,w,h,tw,th};
    }
};
#include "../../modules/map-motion/Props.hpp"
#if TWIN_LANDSCAPES
namespace landscape {
static struct {unsigned id,w,h,x,y,count;} pages;
static bool pixels=true;
}
#endif
#include "../../modules/map-action/MapAction.hpp"

static Panes draw(bool cleared,int x,int y) {
    const Record original=save;
    Panes p{};
#if TWIN_LANDSCAPES
    for(int i=0;i<4;++i)p.materials[i].mem=&p.textures[i];
    for(int i=0;i<2;++i){
        p.doors[i].material=&p.materials[i+2];
        p.pages[i].material=&p.materials[i];
        p.textures[i].physicalAddress=&p.pages[i];
        p.textures[i].width=landscape::pages.x;
        p.textures[i].height=landscape::pages.y;
    }
#endif
    map_action::landmark(p);
    for(int i=0;i<2;++i)map_action::structure(p,i,cleared);
    map_action::patrols(p,x,y);
    for(int i=0;i<2;++i){
        auto d=p.doors[i],r=p.poles[i],f=p.banners[i];
        assert(d.touched&&r.touched&&f.touched);
        if(d.visible)assert(d.tw>=512&&d.th>=256);
#if TWIN_LANDSCAPES
        if(d.visible)assert(p.textures[i+2].physicalAddress==p.textures[i].physicalAddress);
#endif
        if(r.visible)assert(r.tw==256&&r.th==512);
        if(f.visible)assert(f.tw==256&&f.th==512);
    }
    for(const auto& a:p.actors){
        assert(a.touched);
        if(a.visible)assert(a.tw==128&&a.th==128&&a.v+a.h<=95);
    }
    assert(!std::memcmp(&original,&save,sizeof save));
    return p;
}

int main(){
    std::memset(save.flags,1,sizeof save.flags);
    unsigned contacts=0,flaps=0,reactions=0;
    for(world=1;world<=9;++world){
#if TWIN_LANDSCAPES
        const unsigned widths[]={0,1024,512,1024,512,1024,512,1024,512,400};
        const unsigned heights[]={0,256,768,320,512,256,1024,320,1024,240};
        const unsigned w=widths[world]*2,h=heights[world]*2;
        landscape::pages={unsigned(world),w,h,1024,h>512?1024u:512u,(w>1024||h>1024)?2u:1u};
#endif
        viewX=viewY=0;
        for(mapFrames=0;mapFrames<660;++mapFrames){
            patrol.step(save,world,mapFrames);
            draw(false,200,145);
        }
        // Exercise the original door renderer and the shared ship header.
        Panes base;
        map_motion::structure(base,0,false);
        map_motion::ship(base);
        assert(map_motion::bridgeMask(0)==240);
        if(world==9)continue;
        for(int i=0;i<2;++i){
            const auto& p=encounters::banners[(world-1)*2+i];
            stage=i?Castle:Tower;
            viewX=p.x-200;viewY=p.y-80;
            std::set<std::pair<int,int>> samples,gate;
            for(enterDelay=18;enterDelay>0;--enterDelay){
                auto b=draw(true,200,145);
                const auto& r=i&&world==8?b.actors[3]:b.poles[i];
                if(r.visible)gate.emplace(r.u,r.v);
            }
            assert(gate.size()==4);
            for(int skip:{-1,4,17,32,87}){
                reveal.origin=stage;
                bool animated=false;
                for(reveal.tick=0;reveal.tick<111;++reveal.tick,++mapFrames){
                    if(reveal.tick==skip)reveal.origin=-1;
                    auto b=draw(true,200,145);
                    if(b.doors[0].visible||b.doors[1].visible)animated=true;
#if TWIN_LANDSCAPES
                    if((world==2||world==3)&&!i&&(b.doors[0].visible||b.doors[1].visible))
                        assert(b.doors[0].visible&&b.doors[1].visible);
#endif
                    const auto& flag=b.banners[i];
                    if(flag.visible)samples.emplace(flag.u,flag.v);
                    if(skip>0&&reveal.tick>=skip){
                        assert(!b.doors[0].visible&&!b.doors[1].visible);
                        assert(flag.visible&&b.poles[i].visible);
                    }
                }
                if(skip<0&&!(i&&world==8))assert(animated);
            }
            assert(samples.size()==10);flaps+=samples.size();
        }
        reveal.origin=-1;
        viewX=viewY=0;
        for(int i=0;i<4;++i)patrol.people[i]={};
        auto& a=patrol.people[0];
        a.x=206;a.y=145;a.left=a.visible=true;
        trip={200,145,0,true};
        stage=patrol.encounter(save,world,trip);
        assert(encounters::arena(stage));++contacts;
        std::set<std::pair<int,int>> samples;
        for(danger=38;danger;--danger){
            const auto a=draw(true,200,145).actors[0];
            assert(a.visible);
            samples.emplace(a.u,a.v);
        }
        assert(samples.size()==4);reactions+=samples.size();
        encounters::done(save,world,stage);
        patrol.step(save,world,++mapFrames);
        for(ripple=110;ripple>0;--ripple){
            const auto a=draw(true,200,145).actors[0];
            if(ripple<63)assert(!a.visible);
        }
        assert(!draw(true,200,145).actors[0].visible);
    }
    std::printf("%u patrols, %u contact poses and %u mast frames verified\n",contacts,reactions,flaps);
}
