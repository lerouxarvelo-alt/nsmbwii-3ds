// Compile against the integrated Travel.hpp and generated route headers.
#ifndef TWIN_VINE_EVENTS
#define TWIN_VINE_EVENTS 1
#endif
#include <cassert>
#include <cstdio>
#include <cstring>
namespace campaign {
using u8=unsigned char;
using u16=unsigned short;
using u32=unsigned int;
#include "SaveFormat.hpp"
#include "Travel.hpp"

static Record save;
static Record& record(){return save;}
static Trip trip;
static int focus,world,stage,errorTimer,viewX,viewY;
static unsigned mapFrames,writes;
static void recordPosition(){++writes;save.events[world]=static_cast<u8>(focus);}
static void feedback(unsigned){}
struct Pad {bool tap; unsigned hit;};
struct Panes {
    int count=0;
    int* numbered(const char* name,int i){
        assert(!std::strcmp(name,"WiyVine")&&i==count&&i<22);
        ++count;
        return &count;
    }
    static void show(int*,bool active){assert(!active);}
    static void blit(int*,int x,int y,int u,int v,int w,int h,int dw,int dh,int W,int H){
        assert(dw==w&&dh==h&&W==256&&H==512);
        assert(w>0&&h>0&&u>=1&&v>=1&&u+w<W&&v+h<H);
        assert(x<400&&y<240&&x+w>0&&y+h>0);
    }
};
#include "VineEvents.hpp"

static void reloads(){
    // Save and reload through the real checked journal layout. The
    // transition itself is transient and only the selected state persists.
    world=5;
    stage=4;
    Journal j{};
    j.magic=magic;j.format=revision;j.seq=11;
    j.slots[1].score=24000;
    j.slots[2].events[63]=2;
    for(int a=0;a<3;++a)for(int b=0;b<3;++b){
        if(vines::clip(a,b)<0)continue;
        clearSlot(save);
        save.world=world;save.node=stage;save.active=1;save.events[5]=stage;
        save.events[63]=a;
        save.flags[4][1]=Normal;
        save.events[10]=1;
        mapFrames=155;
        vine_events::reset();
        vine_events::change(save,b);
        copySlot(j.slots[0],save);
        ++j.seq;j.crc=checksum(j);
        assert(valid(j));
        auto* file=std::tmpfile();assert(file);
        assert(std::fwrite(&j,sizeof(j),1,file)==1);
        clearSlot(save);
        vine_events::reset();
        Journal read{};
        std::rewind(file);
        assert(std::fread(&read,sizeof(read),1,file)==1);
        std::fclose(file);
        assert(valid(read));
        copySlot(save,read.slots[0]);
        assert(!vine_events::sequencePlusOne&&!vine_events::goalPlusOne);
        assert(vines::state(save)==unsigned(b)&&save.node==stage&&save.events[10]==1);
        assert(read.slots[1].score==24000&&read.slots[2].events[63]==2);
        read.slots[0].events[63]^=1;
        assert(!valid(read));
        read.seq--;
        assert(later(j,read));
    }
    alignas(u32) u8 legacy[1592]={};
    u32 header[]={magic,1,100,0};
    std::memcpy(legacy,header,sizeof(header));
    std::memcpy(legacy+16,&save,524);
    u32 check=digest(legacy,1588);
    std::memcpy(legacy+1588,&check,4);
    Journal loaded{};
    assert(importV1(loaded,legacy,sizeof(legacy))&&valid(loaded));
    assert(vines::state(loaded.slots[0])==vines::state(save));
}

static void animations(){
    world=5;
    save.events[63]=255;
    assert(vines::state(save)==0);
    int transitions=0;
    for(int a=0;a<3;++a)for(int b=0;b<3;++b){
        int clip=vines::clip(a,b);
        if(clip<0)continue;
        ++transitions;
        for(const auto& plant:vine_events::plants){
            const auto first=vine_events::frame(plant,b,clip,0);
            const auto last=vine_events::frame(plant,b,clip,90);
            assert((first.w>0&&first.h>0)==bool(plant.mask&(1u<<a)));
            assert((last.w>0&&last.h>0)==bool(plant.mask&(1u<<b)));
        }
        vine_events::reset();
        save.events[63]=a;
        mapFrames=0;
        vine_events::change(save,b);
        for(mapFrames=0;mapFrames<157;++mapFrames){
            assert(!vine_events::handle({false,0}));
            viewY=16;
            for(viewX=0;viewX<=600;viewX+=150){
                Panes p;
                vine_events::draw(p);
                assert(p.count==22);
            }
        }
        assert(int(vines::state(save))==b);
    }
    assert(transitions==5&&vines::clip(1,0)<0);
    stage=4;
    for(int i=0;i<3;++i){
        save.events[63]=i;
        vine_events::completed(save);
        assert(int(vines::state(save))==(i+1)%3);
        vine_events::reset();
        assert(int(vines::state(save))==(i+1)%3);
    }
}

static unsigned total=0,detours=0,changes=0,longest=0;
static void walk(int from,int target,unsigned mode){
    assert(from!=target);
    const auto& g=land(5);
    vine_events::reset();
    mapFrames=140;
    save.events[63]=mode;
    errorTimer=0;
    focus=from;
    trip.reset(stop(g,indexOf(g,from)));
    if(!trip.plan(save,5,from,target)){
        ++detours;
        assert(vine_events::detour(save,target));
    }
    unsigned seen=0;
    while(vine_events::goalPlusOne||trip.active){
        assert(++seen<2500);
        ++mapFrames;
        Pad pad{total%3==1,total%3==2?1u:0u};
        if(vine_events::handle(pad))continue;
        if(!trip.active)continue;
        const Link& link=links[absInt(trip.legs[trip.cursor])-1];
        assert(gateOpen(save,5,link));
        assert(vines::walkable(trip.vineState,5,link));
        assert(trip.vineState==vines::state(save));
        if(trip.advance(focus)){
            const auto& end=stop(g,indexOf(g,focus));
            assert(trip.x==end.x&&trip.y==end.y);
        }
    }
    assert(errorTimer==0&&focus==target);
    if(vines::state(save)!=mode)++changes;
    if(seen>longest)longest=seen;
    ++total;
}
static void survey(){
    const auto& g=land(5);
    int maskCount=0;
    for(unsigned mask=0;mask<256;++mask){
        save={};
        save.flags[3][38]=Normal;
        int stages[]={1,2,3,22,4,5,21,21};
        for(int j=0;j<8;++j)if(mask&(1u<<j))save.flags[4][stages[j]]|=j==7?Alternate:Normal;
        bool valid=true;
        for(int id:stages)if(save.flags[4][id]&&!unlocked(save,5,id))valid=false;
        if(!valid)continue;
        ++maskCount;
        for(int i=0;i<g.count;++i){
            int from=stop(g,i).id;
            if(!unlocked(save,5,from))continue;
            for(unsigned mode=0;mode<3;++mode){
                for(int d=0;d<4;++d){
                    save.events[63]=mode;
                    int target=nearby(save,5,from,d==0?1:d==1?-1:0,d==2?1:d==3?-1:0);
                    if(target>=0){
                        assert(unlocked(save,5,target));
                        walk(from,target,mode);
                    }
                }
                for(int j=0;j<g.count;++j){
                    int to=stop(g,j).id;
                    if(!unlocked(save,5,to)){
                        assert(!trip.plan(save,5,from,to));
                        assert(!vine_events::detour(save,to));
                    }else if(to!=from)walk(from,to,mode);
                }
            }
        }
    }
    assert(detours&&changes&&writes);
    std::printf("%d legal clear masks, %u journeys, %u detours, %u layout changes, longest %u ticks\n",
        maskCount,total,detours,changes,longest);
    world=1;
    save={};
    save.events[63]=1;
    vine_events::completed(save);
    assert(vines::state(save)==1);
    trip.reset(stop(land(1),0));
    assert(trip.plan(save,1,0,1));
    int current=0;
    while(trip.active)trip.advance(current);
    assert(current==1&&nextWorld(save,1,1)==1);
    assert(allCoins(save,1)==false&&resumeAt(save,1)==1&&!house(1));
}
}
int main(){
    campaign::reloads();
    campaign::animations();
    campaign::survey();
}
