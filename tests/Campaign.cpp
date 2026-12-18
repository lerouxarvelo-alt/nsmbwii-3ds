// Host tests exercise exactly the same header-only code as the ARM build.
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <utility>
using u8=std::uint8_t;
using u16=std::uint16_t;
using u32=std::uint32_t;
#define TWIN_EVENTS 1
#include "SaveFormat.hpp"
#include "Travel.hpp"
#include "Unlock.hpp"
#include "MapEvents.hpp"
#include "Satchel.hpp"
#include "Input.hpp"
#include "Rescue.hpp"

static void fileTests(){
    Journal bank{};
    bank.magic=magic;bank.format=revision;bank.seq=1;
    Record& a=bank.slots[0];
    a.world=3;a.node=4;a.active=1;
    a.events[10]=1;a.best[2][4]=256;a.misses[2][4]=7;
    bank.noItems=2;
    bank.crc=checksum(bank);
    assert(valid(bank));
    for(unsigned i=0;i<sizeof(bank);++i){
        Journal bad=bank;
        ((u8*)&bad)[i]^=u8(1<<(i&7));
        assert(!valid(bad));
    }
    for(int idx=0;idx<4;++idx){
        auto t=bank;
        auto& r=t.slots[0];
        if(idx==0)r.costume=4;
        if(idx==1)r.world=10;
        if(idx==2)r.node=48;
        if(idx==3)t.noItems=4;
        t.crc=checksum(t);
        assert(!valid(t));
    }
    auto b=bank;b.seq=~0u;
    assert(later(bank,b)&&!later(b,bank)&&!later(bank,bank));
    copySlot(bank.slots[1],a);
    clearSlot(a);
    assert(!a.active&&!a.best[2][4]&&bank.slots[1].best[2][4]==256);
    assert(bank.slots[1].misses[2][4]==7&&bank.slots[1].events[10]==1);
    u32 old[398]={magic,1,38,3};
    std::memcpy((u8*)old+16+2*524,&bank.slots[1],524);
    old[397]=digest((const u8*)old,sizeof(old)-4);
    assert(!importV1(b,(const u8*)old,1591));
    assert(importV1(b,(const u8*)old,sizeof(old)));
    assert(valid(b)&&b.slots[2].active&&b.slots[2].node==4&&b.slots[2].events[10]==1);
    assert(b.slots[2].best[2][4]==0&&b.slots[2].misses[2][4]==0);
    old[5]^=2;assert(!importV1(b,(const u8*)old,1592));
}
static void items(){
    picker_ui::State panel{};
    assert(!panel.open);
    panel.poll(true,true,90,155,true,true);
    assert(panel.open);
    for(int i=0;i<200;i++)panel.poll(true,true,90,155,true,true);
    assert(panel.open&&!panel.selected);
    panel.poll(true,false,0,0,true,true);
    panel.poll(true,true,90,155,true,true);
    assert(!panel.open&&!panel.consume(false)&&panel.consume(true)==2&&!panel.consume(true));
    panel={};
    for(int i=0;i<250;++i){
        panel.poll(false,true,90,155,true,true);
        panel.poll(false,false,0,0,true,true);
        assert(!panel.open&&!panel.consume(true));
    }
    assert(picker_ui::pick(9,115,true,true)==10&&picker_ui::pick(96,115,true,true)==11);
    assert(!picker_ui::pick(182,119,true,false)&&!picker_ui::pick(20,135,false,true));
    assert(!picker_ui::pick(183,220,true,true)&&!picker_ui::pick(8,200,true,true));
    for(int i=0;i<9;++i)assert(picker_ui::pick(30+i%3*58,150+i/3*30,false,false)==i+1);
    using namespace satchel;
    Record a{};
    assert(landReward(a,1,33,false,true)<0);
    assert(landReward(a,1,33,true,false)<0);
    assert(landReward(a,1,33,true,true)==Mushroom&&a.stock[Mushroom]==3);
    assert(use(a,Mushroom,false)&&a.stock[Mushroom]==2);
    assert(!use(a,Mushroom,false)&&a.stock[Mushroom]==2);
    grant(a,Star,2);
    assert(use(a,Star,true)&&hasStar(a)&&!use(a,Star,true)&&a.stock[Star]==1);
    for(int suit=1;suit<=3;++suit){
        int k=Fire+suit;
        grant(a,k,110);
        assert(a.stock[k]==99&&!use(a,k,false));
        assert(use(a,k,true)&&a.costume==suit&&a.stock[k]==98&&a.ordinary==2);
        assert(!use(a,k,true)&&a.stock[k]==98);
    }
    assert(!use(a,-1,true)&&!use(a,7,true));
}
struct Host {
    int collected=0,end=0,landings=0,opened=0,awards=0,exits=0;
    void collect(rescue::Point,int n){assert(++collected==n);}
    void finishEnemies(){++end;}
    void land(rescue::Point){++landings;}
    void release(rescue::Point){++opened;}
    void showReward(rescue::Point){++awards;}
    bool leave(){return ++exits>5;}
};
static void ambush(){
    rescue::Arena room{0x121,{128,128},{}};
    rescue::State s{};Host host;
    ice::Box p={0,-130,6,22};
    for(int j=0;j<8;j++)room.spots[j]={u16(32*j+150),128};
    for(int i=7;i>=0;--i){
        p.x=room.spots[i].x;
        for(int f=0;f<15;++f)s.step(host,room,p);
        assert(s.count==8-i&&host.collected==8-i);
    }
    assert(host.end==1&&s.mask==255);
    for(int n=0;n<200;++n){p.x=12;s.step(host,room,p);}
    assert(host.landings==1&&!host.opened&&!host.awards);
    for(int n=0;n<400;++n){p.x=128;s.step(host,room,p);}
    assert(host.opened==1&&host.awards==1&&host.exits==6);
    assert(s.phase==rescue::Phase::Finished);
}
static void maps(){
    Record r{};
    assert(accessible(r,1)&&!accessible(r,2)&&!accessible(r,9));
    assert(!unlocked(r,1,2)&&unlocked(r,1,1));
    assert(nextWorld(r,1,1)==1);
    r.flags[0][Canon]=Normal;
    assert(accessible(r,5)&&!accessible(r,4)&&nextWorld(r,1,-1)==5);
    r={};
    for(int w=1;w<=8;++w){
        assert(accessible(r,w));
        auto& g=land(w);
        // Unlock all normal and alternate exits, in a valid play order.
        for(int pass=0;pass<16;pass++)for(int j=1;j<g.count;++j){
            int id=stop(g,j).id;
            if(!unlocked(r,w,id))continue;
            for(int gate:{1,2}){
                if(r.flags[w-1][id]&gate)continue;
                unsigned before=opening::available(r,w);
                r.flags[w-1][id]|=gate;
                reveal.begin(r,w,id,before);
                for(int k=0;k<reveal.count;k++){
                    auto& t=reveal.path[k];
                    int dest=indexOf(g,links[t.entry].to);
                    assert(t.at(0).x==stop(g,j).x&&t.at(0).y==stop(g,j).y);
                    assert(t.at(54).x==stop(g,dest).x&&t.at(54).y==stop(g,dest).y);
                    for(int f=0;f<110;++f){
                        reveal.tick=f;
                        auto at=reveal.aim({stop(g,j).x,stop(g,j).y});
                        assert(at.x>-128&&at.x<g.width+128&&at.y>-128&&at.y<g.height+128);
                    }
                }
            }
        }
        assert(accessible(r,w+1)&&!allCoins(r,w));
    }
    for(int w=1;w<=8;w++)assert(!unlocked(r,9,w));
    for(int w=1;w<=8;w++){
        auto& g=land(w);
        for(int j=1;j<g.count;++j){
            int id=stop(g,j).id;
            if(mainCourse(id))r.flags[w-1][id]|=Coins;
        }
        assert(unlocked(r,9,w)&&allCoins(r,w));
        if(w<8)assert(!unlocked(r,9,w+1));
    }
    int routes=0,levels=0;
    for(int w=1;w<=9;++w){
        auto& g=land(w);
        assert(g.count<=maxStops&&indexOf(g,0)==0);
        assert(resumeAt(r,w)==1);
        for(int j=0;j<g.count;++j){
            auto& a=stop(g,j);
            assert(unlocked(r,w,a.id));
            levels+=mainCourse(a.id);
            for(auto d:{std::pair<int,int>{1,0},{-1,0},{0,1},{0,-1}}){
                int choice=nearby(r,w,a.id,d.first,d.second);
                assert(choice==-1||unlocked(r,w,choice));
            }
            for(int k=0;k<g.count;k++)if(k!=j){
                auto& b=stop(g,k);
                Trip travel{};travel.reset(a);
                assert(travel.plan(r,w,a.id,b.id)&&travel.active);
                int arrived=-1,steps=0;
                while(travel.active){
                    travel.advance(arrived);
                    assert(++steps<20000&&travel.rise>=0&&travel.rise<40);
                }
                assert(arrived==b.id&&travel.x==b.x&&travel.y==b.y);
                ++routes;
            }
        }
    }
    encounters::Scene scene{};
    for(auto& e:encounters::patrols){
        auto& p=scene.people[e.id];
        assert(e.id<4&&e.count>=2);
        for(unsigned j=0;j<2500;++j){
            p.move(e,j);
            if(p.visible)assert(p.hit(p.x,p.y,0));
        }
    }
    encounters::done(r,1,33);
    assert(r.events[encounters::index(1)]==3);
    for(int n=0;n<3;++n)encounters::done(r,1,1);
    assert(!r.events[encounters::index(1)]);
    std::printf("%d main courses, %d directed trips, %zu patrols\n",levels,routes,
                sizeof(encounters::patrols)/sizeof(*encounters::patrols));
#ifdef REAL_ROUTES
    assert(levels==77);
    assert(sizeof(encounters::patrols)/sizeof(*encounters::patrols)==15);
#endif
}
int main(){
    fileTests();items();ambush();maps();
    std::puts("Save migration, damage detection, touch, rewards, rescue and routes passed.");
}
