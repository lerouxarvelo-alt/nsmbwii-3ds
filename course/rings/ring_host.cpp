// Native prize selection stays in the game. This checks only the optional
// single-player replacement at the final item creation call.
#include <cassert>
#include <cstdio>
#include "Reserve.hpp"
#define mw_bl(addr)
#ifndef TWIN_ICE
#define TWIN_ICE 1
#endif
#ifndef TWIN_PROPELLER
#define TWIN_PROPELLER 1
#endif
#ifndef TWIN_PENGUIN
#define TWIN_PENGUIN 1
#endif
using s64 = long long;
using u8 = unsigned char;
using u16 = unsigned short;
struct Vec3f { float x,y,z; };
enum class ItemType { cKinoko,cFlower,cLife,cLeaf,cGold,cMini,cStar };
struct ItemBase {
    int id;
    ItemBase& getId() { return *this; }
    int getValue() const { return id; }
};
struct ItemMgr {
    mutable ItemBase item;
    mutable unsigned count;
    bool fail;
    ItemBase* createItem(const Vec3f& pos,s64 flags,ItemType) const {
        assert(pos.x==128 && pos.y==-300 && pos.z==0);
        ++count;
        item.id=int(flags);
        return fail ? nullptr : &item;
    }
};
static reserve::Box pocket;
static bool active=true;
static bool stockEnabled() { return active; }
namespace campaign {
static unsigned key;
static unsigned levelKey() { return key; }
}
struct StageInfo {
    u8 area,zone,mode;
    static StageInfo* instance() { static StageInfo stage; return &stage; }
};
struct PlayerMgr {
    int players;
    int numPlayers() const { return players; }
    static PlayerMgr* instance() { static PlayerMgr party{1}; return &party; }
};
#include "RingPrizes.hpp"

int main() {
    ItemMgr mgr{};
    unsigned tests=0, areas=0;
    auto test=[&](ItemType item,outfit::Form expected,int owner=0) {
        ++tests;
        pocket={};
        pocket.stored=outfit::Propeller;
        pocket.departing=outfit::Ice;
        pocket.exitTicks=17;
        auto* result=twinRingPrize(&mgr,{128,-300,0},(7LL<<24)|(owner<<16),item);
        assert(mgr.count==tests && result==(mgr.fail ? nullptr : &mgr.item));
        assert(pocket.find(mgr.item.id)==expected);
        assert(pocket.stored==outfit::Propeller && pocket.departing==outfit::Ice);
        assert(pocket.exitTicks==17);
        pocket.forget(mgr.item.id);
        assert(!pocket.flying());
    };
    auto& stage=*StageInfo::instance();
    auto& players=PlayerMgr::instance()->players;
    for(const auto& choice:wii_ring::choices) {
        if(!choice.key) continue;
        ++areas;
        campaign::key=choice.key;
        stage={choice.area,choice.zone,0};
        const auto enabled=choice.form==outfit::Ice ? TWIN_ICE :
            choice.form==outfit::Propeller ? TWIN_PROPELLER : TWIN_PENGUIN;
        test(ItemType::cFlower,enabled ? choice.form : outfit::Plain);
        test(ItemType::cKinoko,outfit::Plain);
        test(ItemType::cLife,outfit::Plain);
        test(ItemType::cLeaf,outfit::Plain);
        test(ItemType::cGold,outfit::Plain);
        test(ItemType::cFlower,outfit::Plain,1);
        players=2;
        test(ItemType::cFlower,outfit::Plain);
        players=1;
        stage.mode=1;
        test(ItemType::cFlower,outfit::Plain);
        stage.mode=0;
        active=false;
        test(ItemType::cFlower,outfit::Plain);
        active=true;
        mgr.fail=true;
        test(ItemType::cFlower,outfit::Plain);
        mgr.fail=false;
        stage.zone=0xff;
        test(ItemType::cFlower,outfit::Plain);
        stage.zone=choice.zone;
        stage.area=0xff;
        test(ItemType::cFlower,outfit::Plain);
        stage.area=choice.area;
        campaign::key=0;
        test(ItemType::cFlower,outfit::Plain);
    }
    assert(areas);
    std::printf("%u ring award checks in %u rooms\n",tests,areas);
}
