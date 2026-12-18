// These tests run without the original game files.
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
using u8=std::uint8_t;
using u16=std::uint16_t;
using u32=std::uint32_t;
#include "SaveFormat.hpp"
#include "Lens.hpp"
#include "Roll.hpp"
#include "MovieStream.hpp"
#define HOST_OUTRO 1
#include "BossOutro.hpp"

static bool unlocked(const Record&,int,int){return true;}
#include "GuestRequests.hpp"

static void friendsTest(){
    using namespace friends;
    for(int clock=0;clock<=999;++clock){
        Record r{};
        assert(!target(r,1)&&!house(r,1));
        r.flags[0][1]=1;
        schedule(r,1,1);
        assert(!target(r,1));
        r.flags[0][3]=3;
        schedule(r,1,3);
        assert(target(r,1)==1);
        prepare(r,1,1,false);
        assert(!visit.reach(clock));
        visit.found=visit.carried=true;
        if(clock&1)assert(visit.damage());
        assert(visit.reach(clock));
        assert(!visit.reach(clock)&&!visit.damage());
        assert(visit.fireworks()==unsigned(clock%10?clock%10:1));
        assert(!complete(r,1,1,false)&&target(r,1)==1);
        assert(complete(r,1,1,true)==((clock&1)?1:3));
        assert(!target(r,1)&&(r.flags[0][1]&32));
        assert(!complete(r,1,1,true));
        int n=clock%10;
        int award=house(r,1);
        constexpr int colors[10]={2,2,2,1,1,1,1,1,1,3};
        assert(award==colors[n]);
        schedule(r,1,1);
        assert(!target(r,1));
        auto stage=houseStage(award);
        prepare(r,1,stage,false);
        assert(!visit.active()&&!visit.rewardRoom);
        complete(r,1,stage,true);
        assert(house(r,1)==award);
        prepare(r,1,stage,true);
        assert(visit.rewardRoom);
        complete(r,1,stage,false);
        assert(house(r,1)==award);
        complete(r,1,stage,true);
        assert(!house(r,1));
        schedule(r,1,1);
        assert(target(r,1)==3);
    }
    Visit v{};
    v.start(0x101,false);
    v.found=v.carried=true;
    assert(v.damage()&&v.damage()&&v.lost&&!v.active());
    assert(!v.reach(222)&&!v.lives());
    puts("PASS  guest rescue, 1000 clock results, reward houses, retry and duplicate clears");
}
static void movieTest(){
    using namespace scene_stream;
    Directory d{0x4d435457,1,2,4,{28,64,64}};
    assert(d.valid(64)&&!d.valid(63));
    ++d.offset[1];assert(!d.valid(64));--d.offset[1];
    d.duration=3;assert(!d.valid(64));
    d.duration=4;d.count=capacity+1;assert(!d.valid(64));
    Word data[18]{};
    std::array<Word,textureBytes/4+2> buffer{};
    auto* pixels=buffer.data()+1;
    buffer.front()=buffer.back()=0x234abcd;
    data[0]=1u<<16;
    data[9]=(1u<<16)|2047;
    data[1]=123;data[17]=456;
    assert(unpack(data,sizeof(data),pixels));
    assert(pixels[0]==123&&pixels[textureBytes/4-1]==456);
    assert(!unpack(data,sizeof(data)-1,pixels));
    assert(!unpack(data,sizeof(data)-4,pixels));
    assert(!unpack(data,packetBytes+1,pixels));
    data[9]=data[0];assert(!unpack(data,sizeof(data),pixels));
    for(Word start=0;start<=2050;++start){
        data[0]=(2u<<16)|start;
        bool valid=start<2048&&(start&63)!=63;
        assert(unpack(data,68,pixels)==valid);
    }
    assert(buffer.front()==0x234abcd&&buffer.back()==0x234abcd);
    puts("PASS  movie directory size and packet boundaries across all 2048 tiles");
}
static void creditsTest(){
    roll::Timeline<3> script{};
    constexpr roll::Letter letters[]={{0,0,1,0,1},{2,16,2,0,2},{3,30,3,0,1}};
    script.start(letters,3600,4,899);
    assert(!script.total);
    for(int j=0;j<15;++j){
        for(int i=0;i<9;++i)script.tick();
        assert(script.strike(0,-1).coins==1);
        assert(script.strike(0,-1).index==-1);
    }
    assert(script.total==15&&script.cells[0].open());
    assert(script.strike(1,1).coins==0&&script.cells[1].open());
    assert(script.strike(3,-1).index==-1&&script.strike(-1,1).index==-1);
    for(unsigned i=script.frames;i<3600;++i){
        script.tick();assert(script.begin<=script.end&&script.end<=3);
    }
    assert(script.begin==3&&script.total==15);
    for(const auto& p:script.bursts)assert(p.age==0);
    script.start(letters,3600,4,899);
    assert(script.total==0&&!script.cells[0].open());
    puts("PASS  repeated credits block hits, shared hit cooldown, burst expiry and replay");
}
static void lensTest(){
    for(int w=1;w<=9;++w){
        auto& camera=framing::lens;
        camera.reset();
        for(unsigned i=1;i<2000;++i){
            const bool inspect=i>=500&&i<=1000;
            camera.aim(int(i%760),int(i%400));
            camera.update(i,w,760,400,true,i%2?-1:1,false,inspect,0);
            assert(std::isfinite(camera.zoom)&&camera.zoom>=1.f);
            assert(camera.x>=0&&camera.y>=0);
            assert(camera.x+400.f/camera.zoom<=760.01f);
            assert(camera.y+240.f/camera.zoom<=400.01f);
            if(i==920)assert(std::abs(camera.zoom-1.05f)<.001f);
            const auto before=camera;
            camera.update(i,w,760,400,false,0,true,false,1);
            assert(camera.x==before.x&&camera.y==before.y&&camera.zoom==before.zoom);
        }
    }
    for(unsigned world=0;world<=9;++world)for(unsigned s=0;s<48;++s)for(unsigned i=0;i<20;++i){
        bool expected=world>=1&&world<=7&&(s==22||s==24)&&(i==7||i==11);
        assert(outro::shouldExit(256*world+s,i)==expected);
    }
    puts("PASS  nine camera tracks, Select overview, same-frame stability and boss exit gates");
}
int main(){friendsTest();movieTest();creditsTest();lensTest();}
