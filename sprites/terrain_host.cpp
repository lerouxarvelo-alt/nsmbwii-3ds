#include <cassert>
#include <cstdio>
#define WII_TERRAIN_HOST
#define mw_bl(x)
#include "DummyCampaign.hpp"
struct ActorBase {
    struct { int z; } rotation;
    struct { float x,y; } position,posDelta;
};
struct PlayerObject:ActorBase {};
struct StageInfo {
    unsigned area;
    static StageInfo* instance();
};
static StageInfo testStage;
static bool ready=true;
inline StageInfo* StageInfo::instance(){return ready?&testStage:nullptr;}
namespace outfit {struct Contact{ bool floor,blocked,swim,head,left,right; float dy; };}
static int finalCalls,lastAngle;
static void hostUpdateModel(ActorBase* p){++finalCalls;lastAngle=p->rotation.z;}
#include "WiiTerrain.hpp"
int main(){
    using namespace wii_terrain;
    PlayerObject p={};
    p.position={1456,-544};
    outfit::Contact contact={true,false,false,false,false,false,0};
    auto step=[&](){float x=p.posDelta.x; apply(&p,contact); return p.posDelta.x-x;};
    assert(step()==0);
    campaign::selected=0x101;
    ready=false;
    assert(step()==0);
    ready=true;
    testStage.area=1;
    assert(step()==0);
    testStage.area=0;
    assert(step()==.5f);
    contact.right=true;
    assert(step()==0);
    contact.right=false;
    contact.floor=false;
    assert(step()==0);
    contact.floor=true;
    contact.blocked=true;
    assert(step()==0);
    contact.blocked=false;
    contact.dy=3.5f;
    assert(step()==0);
    contact.dy=0;
    contact.swim=true;
    assert(step()==0);
    contact.swim=false;
    p.position.y=-528;
    assert(step()==0);
    p.position.x=4176;
    assert(step()==-.5f);
    contact.left=true;
    assert(step()==0);
    contact.left=false;
    p.position={1356,-553};
    assert(step()>.48f);
    p.position={1464,-544};
    p.posDelta.x=0;
    for(int i=0;i<60;i++){apply(&p,contact);p.position.x+=p.posDelta.x;p.posDelta.x=0;}
    assert(p.position.x==1494);
    unsigned checked=0;
    for(auto& room:rooms)for(unsigned i=room.first;i<room.limit;i++) {
        auto& b=bands[i];
        float x=(b.left+b.right)/2.f;
        float y=b.top+(b.slope?8:0);
        float dx=drift(room.key,room.area,x,y);
        assert(dx!=0 && dx<=3 && dx>=-3);
        assert(drift(0,room.area,x,y)==0);
        assert(drift(room.key,10,x,y)==0);
        ++checked;
    }
    auto& pad=campaign::at<unsigned>(campaign::pad,0x110);
    ActorBase lift={};
    pad=campaign::Up;
    wiiTiltPlatform(&lift);
    assert(finalCalls==1 && lastAngle==0);
    campaign::selected=0x102;
    for(int i=0;i<80;i++)wiiTiltPlatform(&lift);
    assert(lastAngle==0x18000000);
    pad=campaign::Down;
    campaign::connected=false;
    wiiTiltPlatform(&lift);
    assert(lastAngle==0x18000000);
    campaign::connected=true;
    testStage.area=1;
    for(int i=0;i<80;i++)wiiTiltPlatform(&lift);
    assert(lastAngle==-0x18000000);
    pad=campaign::Up|campaign::Down;
    wiiTiltPlatform(&lift);
    assert(lastAngle==-0x18000000);
    campaign::selected=0x204;
    pad=campaign::Up;
    for(int i=0;i<24;i++)wiiTiltPlatform(&lift);
    assert(lastAngle==0);
    testStage.area=0;
    wiiTiltPlatform(&lift);
    assert(lastAngle==0);
    campaign::selected=0;
    wiiTiltPlatform(&lift);
    assert(lastAngle==0 && finalCalls==189);
    std::printf("Checked %u hill segments, player and campaign gates, 60-frame displacement and %d lift calls.\n",checked,finalCalls);
}
