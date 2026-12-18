// Host tests for the same rules used by the ARM build.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iterator>
using u8=std::uint8_t;
using u16=std::uint16_t;
using u32=std::uint32_t;
#include "SaveFormat.hpp"
#include "Blast.hpp"
#include "Panels.hpp"
static int bound(int x,int a,int b){return std::clamp(x,a,b);}
namespace encounters { static bool arena(int id){return id>=40&&id<48;} }
static bool suits=true;
static bool customSuit(int n){return suits&&n>=1&&n<=3;}
#include "Satchel.hpp"
#include "HouseAwards.hpp"
#if REAL_HOUSES
namespace source {
struct NativeItem {const char *n,*path;unsigned bytes,vertices;};
#include "HouseData.hpp"
}
#endif

static void cards(const u8* deck){
    using namespace panels;
    Board board{deck};
    assert(board.flip(-1)==-1&&board.flip(18)==-1&&board.seen==0);
    assert(Board::select(100,100)==-1);
    assert(Board::select(Board::cx(5)+20,Board::depth(5))==-1);
    assert(Board::select(Board::cx(12),Board::depth(12)+22)==-1);
    for(int i=0;i<18;++i) {
        assert(deck[i]<FaceCount);
        assert(Board::select(Board::cx(i),Board::depth(i))==i);
        if(deck[i]>=King)continue;
        assert(board.flip(i)==deck[i]);
        assert(board.open(i)&&board.flip(i)==-1);
        assert((board.result==Sweep)==(board.safe==14));
    }
    assert(board.safe==14&&board.pairs==7&&board.result==Sweep);
    for(int i=0;i<18;++i)assert(board.flip(i)==-1);
    for(auto enemy:{King,Child}){
        Board lose{deck};
        for(int k=0;k<2;++k){
            for(int i=0;i<18;++i)
                if(deck[i]==(k?(enemy==King?Child:King):enemy)){
                    assert(lose.flip(i)==deck[i]&&lose.result==Play);
                    break;
                }
        }
        for(int i=0;i<18&&lose.pairs==0;++i)if(deck[i]<King)lose.flip(i);
        assert(lose.pairs==1&&lose.result==Play);
        for(int i=0;i<18;++i)if(deck[i]==enemy&&!lose.open(i))assert(lose.flip(i)==enemy);
        assert(lose.result==Lost&&lose.pairs==1);
        for(int i=0;i<18;++i)assert(lose.flip(i)==-1);
    }
}
static void credit(){
    using namespace satchel;
    Record r{};
    r.extra=4;r.item=1;r.stock[Penguin]=97;
    unsigned n=123;
    awards.begin(283);
    awards.add(Penguin,7);awards.add(Fire,2);
    awards.add(-1);awards.add(Length);
    awards.lives=2;awards.ready=true;
    assert(awards.finish(r,283,true,n)==Penguin&&n==2);
    assert(r.stock[Penguin]==99&&r.stock[Fire]==2&&r.extra==4&&r.item==1);
    assert(awards.finish(r,283,true,n)==-1&&n==0&&r.stock[Fire]==2);
    for(int i=0;i<3;++i){
        awards.begin(283);awards.add(Star);awards.lives=4;
        awards.ready=i!=0;
        assert(awards.finish(r,i==2?285:283,i!=1,n)==-1&&n==0&&!r.stock[Star]);
    }
    suits=false;
    awards.begin(283);awards.add(Propeller);awards.add(Ice);awards.ready=true;
    assert(awards.finish(r,283,true,n)==Fire&&r.stock[Fire]==4);
    assert(!r.stock[Propeller]&&!r.stock[Ice]);
}
static void shot(){
    using namespace blast;
    // Overlapping balloons with different values can be hit in one shot.
    const Point path[]={{9600,6352,80},{9600,6352,160}};
    const Route rail{0,2,160};
    const Orb orbs[]={{0,0,-8,2},{0,159,8,4}};
    const Room room{0,1,0,2,{9600,10240,12544,13568}};
    short aim[141][2]{};
    for(auto& a:aim)a[1]=32767;
    Flight f{};
    f.start({path,&rail,orbs,&room,aim});
    f.board(5,600,410);assert(f.phase==Walk);
    assert(f.nearby(600,432)==0&&f.nearby(600,394)==-1);
    f.board(0,600,410);
    f.step(0,true);
    assert(f.targets[0].phase==152&&f.targets[1].phase==7);
    for(int i=0;i<21;++i)assert(!f.step(0,true));
    assert(f.phase==Aim);
    for(int k:{-1,1}){
        for(int j=0;j<170;++j)f.step(k,false);
        assert(f.wheel==70*k);
    }
    f.step(0,true);assert(f.phase==Fire);
    unsigned earned=0;
    for(int i=0;i<240;++i)earned+=f.step(1,true);
    assert(earned==6&&f.score==6&&f.hitCount==2&&f.done&&f.phase==Finish);
    assert(f.collect()==0);
}
#if REAL_HOUSES
static void originals(){
    using namespace source;
    for(auto& grid:grids){
        assert(grid[1]<std::size(source::cards));
        for(auto& deck:source::cards[grid[1]])::cards(deck);
    }
    for(auto& rail:routes){
        assert(rail.count>=2&&rail.first+rail.count<=std::size(points));
        unsigned last=0;
        for(unsigned j=0;j<rail.count;++j){
            unsigned end=points[rail.first+j].end;
            assert(end>last);last=end;
        }
        assert(last==rail.length);
    }
    unsigned shots=0;
    for(auto& room:rooms){
        assert(room.count>0&&room.count<=14&&room.first+room.count<=std::size(orbs));
        for(int i=0;i<room.count;++i){
            auto& orb=orbs[room.first+i];
            assert(orb.route>=room.route&&orb.route<room.route+room.routes);
            assert(orb.route<std::size(routes)&&orb.offset<routes[orb.route].length);
            assert(std::abs(orb.step)<routes[orb.route].length&&orb.value>=1&&orb.value<=4);
        }
        blast::Layout layout{points,routes,orbs,&room,aim};
        blast::Flight f{};f.start(layout);
        for(int k=0;k<1800;++k){
            f.step(0,false);
            for(int j=0;j<room.count;++j){
                auto& b=f.targets[j];
                assert(b.phase>=0&&b.phase<routes[orbs[room.first+j].route].length);
                assert(std::isfinite(b.center.x)&&std::isfinite(b.center.y));
            }
        }
        unsigned wins=0,misses=0;
        for(int c=0;c<4;++c)for(int deg=-70;deg<=70;++deg){
            f.start(layout);
            assert(f.nearby(f.cannon(c),432)==c);
            f.board(c,f.cannon(c),416);
            for(int j=0;j<30;++j)f.step(0,false);
            assert(f.phase==blast::Aim);
            f.wheel=deg;
            f.step(0,true);
            unsigned prizes=0;
            for(int t=0;t<240&&!f.done;++t)prizes+=f.step(0,false);
            unsigned value=0,hits=0;
            for(int j=0;j<room.count;++j)if(f.targets[j].popped){
                ++hits;value+=orbs[room.first+j].value;
            }
            assert(f.done&&f.phase==blast::Finish&&f.hitCount==hits);
            assert(f.score==value&&prizes==value);
            if(value)++wins;else ++misses;
            ++shots;
        }
        assert(wins&&misses);
    }
    std::printf("PASS  %zu card sets across %zu houses, %zu rails, %zu balloons and %u shots in %zu rooms\n",
        std::size(source::cards)*6,std::size(grids),std::size(routes),std::size(orbs),shots,std::size(rooms));
}
#endif
int main(){
    const u8 deck[18]={7,1,3,6,2,4,5,5,0,2,8,6,1,4,0,8,7,3};
    cards(deck);credit();shot();
    std::puts("PASS  panel matching, hazards, cannon controls, duplicate and cancelled rewards");
#if REAL_HOUSES
    originals();
#endif
}
