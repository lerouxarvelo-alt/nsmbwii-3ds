#include <cassert>
#include <cstdio>
#include "Reserve.hpp"
#define mw_bl(addr)
using s64=long long;
struct Vec3f {float x,y,z;};
enum class ItemType { cKinoko,cFlower,cStar,cLife,cMini,cBig,cLeaf,cGold };
struct ItemBase {
  int id;
  ItemBase& getId(){return *this;}
  int getValue()const{return id;}
};
struct ItemMgr {
  mutable ItemBase item;
  mutable int creates;
  bool fail;
  ItemBase* createItem(const Vec3f&,s64 data,ItemType) const {
    ++creates;
    item.id=int(data);
    return fail?nullptr:&item;
  }
};
static reserve::Box pocket;
static bool active;
static bool stockEnabled(){return active;}
namespace campaign {
static unsigned key;
static unsigned levelKey(){return key;}
}
struct StageInfo {
  unsigned area;
  static StageInfo* instance(){static StageInfo info;return &info;}
};
#include "Rewards.hpp"
int main(){
 ItemMgr mgr{};
 unsigned tests=0;
 auto test=[&](unsigned key,unsigned area,float x,float y,ItemType type,outfit::Form expected,bool enabled=true,bool roulette=false){
    ++tests;
    pocket={};
    pocket.stored=outfit::Ice;
    pocket.departing=outfit::Penguin;
    pocket.exitTicks=17;
    campaign::key=key;
    StageInfo::instance()->area=area;
    active=enabled;
    auto* item=wiiBlockReward(&mgr,{x,y,0},1000+tests+(roulette?(1u<<29):0),type);
    assert(mgr.creates==tests && item==&mgr.item);
    assert(pocket.find(item->id)==expected);
    assert(pocket.find(item->id+1)==outfit::Plain);
    assert(pocket.stored==outfit::Ice && pocket.departing==outfit::Penguin && pocket.exitTicks==17);
    pocket.forget(item->id);
    assert(!pocket.flying());
 };
 for(auto& e:wii_rewards::locations){
    float x=16*e.x+8,y=-16*(e.y+1);
    test(e.stage,e.area,x,y,ItemType::cFlower,e.form);
    test(e.stage,e.area,x,y,ItemType::cKinoko,outfit::Plain);
    test(e.stage,e.area,x,y,ItemType::cGold,outfit::Plain);
    test(e.stage,e.area,x,y,ItemType::cFlower,outfit::Plain,false);
    test(e.stage,e.area,x+1,y,ItemType::cFlower,outfit::Plain);
    test(e.stage,e.area,x,y-1,ItemType::cFlower,outfit::Plain);
    test(0,e.area,x,y,ItemType::cFlower,outfit::Plain);
    test(e.stage,4,x,y,ItemType::cFlower,outfit::Plain);
 }
 test(0x0101,0,1064,-496,ItemType::cFlower,outfit::Propeller);
 test(0x0101,0,1048,-496,ItemType::cFlower,outfit::Plain);
 test(0x0101,0,1080,-496,ItemType::cFlower,outfit::Plain);
 test(0x0101,0,1064,-512,ItemType::cFlower,outfit::Plain);
 test(0x0101,1,1064,-496,ItemType::cFlower,outfit::Plain);
 test(0x0104,1,4560,-449,ItemType::cFlower,outfit::Ice);
 test(0x0104,1,4560,-446,ItemType::cFlower,outfit::Ice);
 test(0x0104,1,4568,-448,ItemType::cFlower,outfit::Plain);
 test(0x0104,1,4560,-449,ItemType::cKinoko,outfit::Plain);
 test(0x0104,0,4560,-449,ItemType::cFlower,outfit::Plain);
 test(0x0116,0,667,-3139,ItemType::cFlower,outfit::Ice);
 test(0x0116,0,667,-3139,ItemType::cKinoko,outfit::Plain);
 test(0x0116,1,667,-3139,ItemType::cFlower,outfit::Plain);
 test(0x0116,0,640,-3144,ItemType::cFlower,outfit::Ice);
 test(0x0116,0,640,-3148,ItemType::cFlower,outfit::Plain);
 test(0x0116,0,640,-1985,ItemType::cFlower,outfit::Propeller,true,true);
 test(0x0116,0,640,-1985,ItemType::cFlower,outfit::Plain,true,false);
 test(0x0116,0,640,-1985,ItemType::cFlower,outfit::Plain,false,true);
 test(0x0116,0,640,-1985,ItemType::cStar,outfit::Plain,true,true);
 for(auto& e:wii_rewards::wheels) {
    test(e.stage,e.area,e.x,-float(e.y),ItemType::cFlower,e.form,true,true);
    test(e.stage,e.area,e.x,-float(e.y)-.571f,ItemType::cFlower,e.form,true,true);
    test(e.stage,e.area,e.x,-float(e.y)-1,ItemType::cFlower,outfit::Plain,true,true);
    test(e.stage,e.area,e.x+1,-float(e.y),ItemType::cFlower,outfit::Plain,true,true);
    test(e.stage,e.area,e.x,-float(e.y),ItemType::cLife,outfit::Plain,true,true);
 }
 int i=0;
 for(auto& t:pocket.falling)t={++i,outfit::Ice};
 auto* p=wiiBlockReward(&mgr,{1064,-496,0},99,ItemType::cFlower);
 assert(p==&mgr.item && pocket.find(99)==outfit::Plain && pocket.find(4)==outfit::Ice);
 mgr.fail=true;
 assert(!wiiBlockReward(&mgr,{1064,-496,0},99,ItemType::cFlower));
 std::printf("Reward checks passed, %d single-creation calls\n",mgr.creates);
}
