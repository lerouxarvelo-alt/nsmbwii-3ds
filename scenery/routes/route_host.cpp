// Standalone playback checks. Compile with the directory containing RouteData.inc on the include path.
#include <cassert>
#include <cstdio>
#include <cstring>

namespace campaign {
struct Journal { unsigned char flags[9][48]; };
static Journal state;
static Journal& record(){ return state; }
static unsigned world,stage,mapFrames,ripple;
static int viewX,viewY;

struct Panes {
    struct Box { bool visited,visible; } pane[18];
    unsigned count;
    Box* numbered(const char* name,int index){
        bool road=std::strcmp(name,"WiyRoad")==0;
        assert(road ? world==1 : std::strcmp(name,"WiyRoute")==0);
        assert(index>=0&&index<(road?18:world==8?9:4));
        assert(!pane[index].visited);
        pane[index].visited=true;
        ++count;
        return pane+index;
    }
    void show(Box* b,bool active){ b->visible=active; }
    void blit(Box* b,int x,int y,int u,int v,int w,int h,int dw,int dh,int W,int H){
        assert(x<400&&y<240&&x+dw>0&&y+dh>0);
        assert(w>0&&h>0&&dw>0&&dh>0);
        assert(u>0&&v>0&&u+w<W&&v+h<H);
        assert((W==256&&(H==128||H==256))||(world==1&&W==512&&H==128));
        b->visible=true;
    }
};
#include "RouteEvents.hpp"

static void testRoads(){
    using namespace route_events;
    static_assert(sizeof(roads)/sizeof(Road)==18);
    world=1;
    for(unsigned i=0;i<18;i++){
        const auto& r=roads[i];
        viewX=r.x-100;
        viewY=r.y-40;
        stage=r.stage;
        auto& value=record().flags[0][stage];
        // At 1-3 the other exit alone must never expose this path.
        value=r.gate^3;
        Panes hidden{};
        drawRoads(hidden,54);
        assert(hidden.count==18&&!hidden.pane[i].visible);
        begin(value,3);
        value=3;
        bool shown=false;
        for(int tick=-14;tick<=54;++tick){
            Panes current{};
            drawRoads(current,tick);
            bool now=current.pane[i].visible;
            if(tick<=r.start)assert(!now);
            if(shown||tick>=r.end)assert(now);
            shown=now;
        }
        reset();
        Panes reloaded{};
        drawRoads(reloaded,0);
        assert(reloaded.pane[i].visible);
        value=0;
    }
    viewX=viewY=0;
    world=2;
    Panes elsewhere{};
    drawRoads(elsewhere,54);
    assert(!elsewhere.count);
    std::puts("Verified all 18 W1 path clips, independent 1-3 branches, unlock timing and reload.");
}

static void test(){
    using namespace route_events;
    unsigned events=0,checks=0;
    for(world=1;world<=9;++world){
        const Map& map=maps[world];
        bool changed=world!=4&&world!=5&&world!=9;
        assert(bool(map.count)==changed);
        Panes start{};
        draw(start);
        assert(start.count==(changed?(world==8?9u:4u):0u));
        for(unsigned i=0;i<map.count;++i){
            const auto& track=tracks[map.first+i];
            stage=track.gateStage;
            assert(stage<48&&track.gate>=1&&track.gate<=2);
            auto& bits=state.flags[world-1][stage];
            const auto* final=&poses[track.first+track.count-1];
            const auto* initial=atTick(track,0);
            assert(track.count&&initial!=final);
            for(unsigned j=0;j<track.count;++j){
                const auto& pose=poses[track.first+j];
                assert((!j||pose.tick>poses[track.first+j-1].tick)&&pose.tick<=300);
                assert(pose.w&&pose.h&&pose.du&&pose.dv);
                assert(pose.u&&pose.v&&pose.u+pose.du<map.width&&pose.v+pose.dv<map.height);
            }
            unsigned other=track.gate^3u;
            bits=static_cast<unsigned char>(other|28u);
            reset();
            assert(resolve(track)==initial);
            auto before=bits;
            bits|=track.gate;
            begin(before,bits);
            const Pose* expected=initial;
            unsigned n=0,unlocks=0,unlockedAt=0;
            ripple=110;
            for(mapFrames=0;mapFrames<=420;++mapFrames){
                unsigned tick=mapFrames>64?mapFrames-64:0;
                if(tick&&ripple&&advance()){
                    --ripple;
                    if(ripple==42){ ++unlocks; unlockedAt=tick; }
                }
                while(n<track.count&&poses[track.first+n].tick<=tick)
                    expected=&poses[track.first+n++];
                const auto* actual=resolve(track);
                assert(actual==expected);
                viewX=final->x-160;
                viewY=final->y-60;
                Panes p{};
                draw(p);
                assert(p.count==(world==8?9u:4u));
                assert(p.pane[i].visible==bool(actual));
                ++checks;
            }
            assert(resolve(track)==final);
            assert(!ripple&&unlocks==1&&unlockedAt==(track.duration>90?track.duration:68u));
            // Dismissing a transition leaves the permanent route open. Picking
            // up a missing Star Coin on a replay cannot restart a completed path.
            mapFrames=0;
            reset();
            assert(resolve(track)==final);
            begin(3,31);
            assert(resolve(track)==final);
            begin(track.gate,3);
            assert(resolve(track)==final);
            bits=0;
            reset();
            ++events;
        }
    }
    assert(events==20);
    std::printf("Verified %u independent route tracks and %u map frames. Pose size %zu.\n",
                events,checks,sizeof(Pose));
}
}
int main(){campaign::test();campaign::testRoads();}
