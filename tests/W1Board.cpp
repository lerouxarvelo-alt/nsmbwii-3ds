// Host-only touch, navigation, challenge selection and save regression.
// Uses the same map, journal and input headers as the ARM build.
#include <cassert>
#include <cstdint>
#include <initializer_list>
using u8=std::uint8_t;
using u16=std::uint16_t;
using u32=std::uint32_t;
#ifndef TWIN_WORLD_ONE
#define TWIN_WORLD_ONE 1
#endif
#define TWIN_GRASSLAND 1
#define TWIN_HOUSE_EVENTS TWIN_WORLD_ONE
#define TWIN_COIN_HUNT 1
#define TWIN_STOCK 1
#include "SaveFormat.hpp"
#include "Travel.hpp"
#include "CoinHunt.hpp"

struct Pad { u32 hold,hit; bool tap; int x,y; };
enum Key:u32 { A=1,B=2,X=8,Y=16,Start=2048,L=8192,R=16384,Left=0x440000,Right=0x880000 };
struct PlayerStateData { int collectionCoins[3]; };
static int stage,enterDelay,errorTimer,prizeText;
static void feedback(int){}
static void trace(const char*,int,int,int,int){}
#include "CoinScreen.hpp"

#if TWIN_WORLD_ONE
// Keep draw stubs separate from tests of the actual touch handler.
namespace nw { namespace lyt { struct Pane {u8 alpha;}; } }
struct Layout { nw::lyt::Pane* getPane(const char*){return nullptr;} };
struct Panes {
    Layout* l;
    void begin(){}
    template<class... T> void show(T...){}
    template<class... T> void tile(T...){}
    template<class... T> void blit(T...){}
    nw::lyt::Pane* numbered(const char*,int){return nullptr;}
};
struct Player { int playerID; };
struct Party { Player players[1]; };
static Party* players(){return nullptr;}
static Record& record(){static Record r{};return r;}
static int focus=1,world=1,target=-1;
static bool bag;
static Trip trip;
static void chooseStop(int id){target=id;}
#include "RouteBoard.hpp"
static void prompts(){
    using route_board::hint;
    auto travel=hint(90,true,false),view=hint(350,true,false),release=hint(90,false,true);
    auto same=[](route_board::Caption a,route_board::Caption b){
        return a.u==b.u&&a.v==b.v&&a.w==b.w&&a.h==b.h;
    };
    assert(!same(view,travel)&&!same(release,view)&&!same(release,travel));
    for(auto h:{travel,view,release}){
        assert(h.alpha==255&&h.w<=120&&h.h<=20);
        assert(h.u+h.w<=512&&h.v+h.h<=256);
    }
    for(unsigned frame=0;frame<1024;frame++){
        auto idle=hint(frame,true,false);
        assert(same(idle,(frame&256)?view:travel));
        assert(idle.alpha>0&&idle.alpha<=255);
        assert(same(hint(frame,false,false),travel));
        for(bool rest:{false,true}){
            auto pan=hint(frame,rest,true);
            assert(same(pan,release)&&pan.alpha==255);
        }
    }
    // The changing caption is an instruction, never a new touch target.
    auto previous=target;
    for(int x=8;x<130;x+=6){
        Pad tap{0,0,true,x,117};
        assert(route_board::touch(tap)&&!tap.tap&&!tap.hit&&target==previous);
    }
}
static void board(){
    prompts();
    auto& g=land(1);
    for(int room:{27,28,29}){
        auto& slot=record();
        auto old=slot;
        village::leaving.begin(1,room,false,0);
        assert(village::leaving.location==room&&village::leaving.kind==(room==28?3:1));
        for(int f=0;f<100;++f){
            int t=village::leaving.pose(f);
            assert(t==(f<45?30:f<75?74-f:0));
        }
        assert(route_board::canStart(room));
        slot.flags[0][room]=Normal;
        slot.flags[0][1]=Normal|Coins;
        slot.flags[0][Tower]=Normal;
        slot.flags[0][Castle]=Normal;
        slot.stock[2]=3;
        slot.events[49]=1;
        assert(!route_board::canStart(room)&&!village::used(slot,1,0));
        for(int s:{27,28,29})if(room!=s)assert(route_board::canStart(s));
        auto savedFocus=focus;
        focus=room;target=-1;
        Pad press{0,0,true,240,178};
        assert(route_board::touch(press)&&target==-1);
        focus=savedFocus;
        village::leaving.begin(1,room,true,1);
        assert(village::leaving.location==0&&village::leaving.kind==1);
        village::continueGame(slot,1);
        assert(route_board::canStart(room)&&slot.stock[2]==3&&slot.events[49]==1);
        assert(slot.flags[0][1]==29&&slot.flags[0][Tower]==1&&slot.flags[0][Castle]==1);
        slot=old;
    }
    village::leaving={};
#ifdef REAL_ROUTES
    Record r{};
    r.flags[0][4]=Normal;
    assert(nearby(r,1,4,1,-1)==5&&nearby(r,1,4,1,0)==6);
    assert(nearby(r,1,4,0,-1)==29);
    r.flags[0][6]=Normal;
    assert(nearby(r,1,Castle,-1,0)==6);
    r.flags[0][5]=Normal;
    assert(nearby(r,1,5,0,1)==Castle);
    assert(nearby(r,1,Castle,-1,0)==5&&nearby(r,1,Castle,0,1)==6);
#endif
    auto p=Pad{0,0,true,241,175};
    assert(route_board::touch(p)&&target==1);
    bag=true;p.tap=true;
    assert(!route_board::touch(p)&&p.tap);
    bag=false;
    for(int i=0;i<g.count;i++){
        int id=stop(g,i).id;
        auto a=route_board::site(id);
#ifdef REAL_ROUTES
        assert(a.x>=20&&a.x<=300&&a.y>=20&&a.y<=120);
#endif
        if(a.x<0)continue; // synthetic route tables can include optional rooms
        for(int dx:{-13,0,13})for(int dy:{-12,0,12}){
            target=-1;
            p={0,0,true,a.x+dx,a.y+dy};
            assert(route_board::touch(p)&&target==id);
        }
    }
    int used=0;
    for(int i=g.link;i<g.link+g.nlinks;i++){
        auto& e=links[i];
        route_board::Way way(e);
        used+=way.count-1;
        auto from=way.point(0),to=way.point(way.length);
#ifdef REAL_ROUTES
        assert(route_board::hit(from.x,from.y)==e.from);
        assert(route_board::hit(to.x,to.y)==e.to);
        for(int n=1;n<way.count;n++)
            assert((way.path[n].x==way.path[n-1].x)!=(way.path[n].y==way.path[n-1].y));
#endif
    }
    assert(used<=18);
    p={0,0,true,162,220};
    assert(!route_board::touch(p)&&p.hit==Y&&hunt::input(p)&&hunt::choice.open);
    // No empty region of the board may open a legacy Coin Hunt cell.
    for(int x=0;x<320;x++)for(int y=37;y<203;y++){
        p={0,0,true,x,y};stage=0;enterDelay=0;
        if(!route_board::touch(p))assert(hunt::input(p));
        bool go=(x>=94&&x<226&&y>=59&&y<103)||(x>=196&&y>=144);
        assert(bool(enterDelay)==go&&stage==(go?20:0)&&hunt::choice.world()==1);
    }
    p={0,X,false,0,0};
    assert(!route_board::touch(p)&&p.hit==X&&!p.tap&&!hunt::choice.open);
    assert(!hunt::input(p));
    assert(hunt::input({0,Y,false,0,0}));
    p={0,0,true,275,220};
    assert(!route_board::touch(p)&&p.hit==X&&!p.tap&&!hunt::choice.open);
}
#endif

int main(){
    using namespace hunt;
#if TWIN_WORLD_ONE
    board();
    static_assert(stages==1);
#else
    static_assert(stages==5);
#endif
    choice={false,255};
    assert(input({0,Y,false,0,0})&&choice.open&&choice.world()==1);
    for(auto key:{Right,Left,R,L}){
        for(int i=0;i<stages;i++){
            int start=choice.cursor;
            assert(input({0,key,false,0,0}));
            assert(choice.cursor==(start+stages+((key==Right||key==R)?1:-1))%stages);
        }
        assert(choice.world()==1);
    }
    for(int i=0;i<5;i++){
        choice.cursor=0;stage=0;enterDelay=0;
        assert(input({0,0,true,40+60*i,101}));
        assert(choice.world()==(i<stages?i+1:1));
        assert(stage==(i==0?20:0));
    }
    for(auto key:{A,Start}){
        stage=0;enterDelay=0;
        assert(input({0,key,false,0,0})&&stage==20&&enterDelay==18);
        assert(choice.world()>=1&&choice.world()<=stages);
    }
    Record r{};
    r.world=1;r.node=Tower;r.flags[0][1]=29;
    for(int i=1;i<5;i++)r.flags[i][20]=29; // pre-existing extended journal
    choice.cursor=0;
    PlayerStateData ps{{0,0,0}};
    arrive(r,&ps,true,44,0);
    assert(r.flags[0][20]==29&&picked(r)==3*stages&&r.best[0][20]==44);
    assert(r.world==1&&r.node==Tower&&r.flags[0][1]==29);
    finish(r,stages,true,200,7);
    assert(r.best[stages][20]==0);
    assert(input({0,B,false,0,0})&&!choice.open);
}
