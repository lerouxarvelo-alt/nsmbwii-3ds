#pragma once
#include "WiiItem.hpp"
#include "WiiCloud.hpp"
#include "WiiCloudData.hpp"

namespace wii_cloud {
using campaign_item::ItemModel;
constexpr unsigned count = sizeof(blocks) / sizeof(blocks[0]);
static_assert(count == 10, "Missing 4-5 cloud blocks");
static_assert(sizeof(pose) / sizeof(pose[0]) == 60, "Missing cloud block animation frames");

static bool level() { return campaign::levelKey() == 0x0405; }
// A propeller drill can land directly on Lakitu. Give the native cloud
// state the complete D-pad and jump input immediately after boarding.
static bool riding(PlayerObject* p) {
    if(!p || !level())return false;
    auto* state = p->stateMgr.getStateID();
    return state == &PlayerObject::StateID_Cloud || state == &PlayerBase::StateID_Cloud;
}
static void fetch(ResourceMgr* mgr) {
    if(level())for(auto& part : parts)ItemModel::load(mgr, part.name, part.path);
}
static void unload(ResourceMgr* mgr) {
    for(auto& part : parts)ItemModel::release(mgr, part.name);
}

// This module owns the actor and collider. Only the native collision manager
// receives the rectangle. No borrowed stage sprite or hidden tile is needed.
struct Body {
    alignas(ActorBase) unsigned char base[sizeof(ActorBase)];
    alignas(RectCollider) unsigned char shape[sizeof(RectCollider)];
    ActorBase* owner;
    RectCollider* rect;
    void attach(const Block& block, float z, unsigned layer);
    void detach() {
        if(!rect)return;
        auto* mgr = ActorBgCollisionMgr::instance();
        if(mgr && mgr->activeListContains(*rect))mgr->removeFromList(*rect);
        rect->~RectCollider();
        rect = nullptr;
        owner->~ActorBase();
        owner = nullptr;
    }
};
struct Unit {
    Body body;
    Trigger trigger;
    int cloud;
    unsigned wait;
};
static Unit units[count];
static unsigned time;
static ItemModel models[4][2];

static void strike(BgCollision* rect, ActorBgCollisionCheck* other, bool fromAbove) {
    auto* mgr = PlayerMgr::instance();
    auto* p = mgr ? mgr->getPlayer(0) : nullptr;
    if(!p || !other || other->getOwner() != p || !level())return;
    if(fromAbove && !p->isStatus(PlayerStatus::cHipAttackFall) &&
       !p->isStatus(PlayerStatus::cHipAttackLand) && p->powerup != Powerup::cMega)return;
    for(auto& unit : units)if(rect == unit.body.rect)unit.trigger.hit();
}
static void head(BgCollision* rect, ActorBgCollisionCheck* other) {
    strike(rect, other, false);
}
static void foot(BgCollision* rect, ActorBgCollisionCheck* other) {
    strike(rect, other, true);
}
inline void Body::attach(const Block& block, float z, unsigned layer) {
    if(rect)return;
    auto* mgr = ActorBgCollisionMgr::instance();
    if(!mgr)return;
    // Gold's constructor consumes the last course-spawn packet. It is only
    // valid during a native spawn. This private actor has no such packet.
    auto& current = *reinterpret_cast<ActorBase::CreateInfo* volatile*>(0x005e2cb8);
    auto* prior = current;
    current = nullptr;
    owner = ::new(base) ActorBase();
    current = prior;
    owner->position = owner->lastPosition = Vec3f(block.centerX(), block.centerY(), z);
    owner->layer = layer;
    RectCollider::Info info = {Vec2f(0,0), Vec2f(12,12), Vec2f(-12,12), Vec2f(12,-12), 0};
    rect = ::new(shape) RectCollider();
    rect->setup(owner, info);
    rect->setType(BgCollision::TYPE_SOLID);
    rect->setCallback(foot, head, nullptr);
    mgr->addToList(*rect);
}

static void clear() {
    for(auto& unit : units) {
        unit.body.detach();
        unit.trigger = {};
        unit.cloud = -1;
        unit.wait = 0;
    }
    for(auto& pair : models)for(auto& part : pair)part.clear();
    time = 0;
}

static void adjust(Unit& unit, const Block& block) {
    if(!unit.wait)return;
    --unit.wait;
    auto* mgr = CourseActorMgr::instance();
    auto* cloud = mgr ? mgr->searchById(ActorUniqueID(unit.cloud)) : nullptr;
    if(!cloud || cloud->profileId != ProfileId::JugemCloudCoin ||
       !cloud->isActorActive() || cloud->isDeleteRequested())return;
    // 0x001dd02c initializes the two counters. Re-enable Wii's 600-frame
    // unit in just this cloud, after creation and before it can be ridden.
    auto* values = reinterpret_cast<u32*>(reinterpret_cast<u8*>(cloud) + 0x10ec);
    if(values[0] != 1 || values[1] > 900 || values[2] > 900u * (block.settings >> 4))return;
    values[1] = 600;
    if(block.lifetime()) {
        const unsigned elapsed = 900u * (block.settings >> 4) - values[2];
        if(elapsed < block.lifetime())values[2] = block.lifetime() - elapsed;
    }
    unit.wait = 0;
#ifdef TWIN_DEBUG
    campaign::trace("cloud timer", block.x, values[1], values[2], cloud->spriteData1);
#endif
}

static bool release(Unit& unit, const Block& block, PlayerObject* p) {
    auto* mgr = CourseActorMgr::instance();
    if(!mgr)return false;
    // Gold has the matching coin-throwing variant of Lakitu, even though
    // retail has no cloud-block sprite. It creates the correct child, throws
    // native collectible coins and exposes its cloud after Lakitu is defeated.
    ActorBase::CreateInfo info{};
    info.profileId = ProfileId::JugemCloudCoin;
    info.spriteData1 = block.nativeSettings();
    info.actorInfo = reinterpret_cast<ActorInfo*>(0x00574594);
    info.position = Vec3f(block.centerX(), block.bottom() + 8.f, p->position.z);
    info.layer = p->layer;
    auto* cloud = mgr->create(&info);
    if(!cloud)return false;
    unit.cloud = cloud->getId().getValue();
    unit.wait = 10;
#if TWIN_AMBIENT
    playSfx(wii_ambient::CloudBlock, info.position, false);
#endif
    spawnEffect(BR_Em_CloudOn, info.position);
#ifdef TWIN_DEBUG
    campaign::trace("cloud spawn", block.x, block.y, unit.cloud, block.settings);
#endif
    return true;
}

static void tick(PlayerObject* p) {
    if(!level())return;
    auto* room = StageInfo::instance();
    if(!room || room->area)return;
    time = (time + 1) % 60;
    for(unsigned i = 0; i < count; ++i) {
        auto& unit = units[i];
        const auto& block = blocks[i];
        auto& state = unit.trigger;
        state.step();
        if(state.request())state.start(release(unit, block, p));
        adjust(unit, block);
        const float dx = p->position.x - block.centerX();
        if(state.phase == Trigger::Opening || state.phase == Trigger::Spent ||
           room->zone != block.zone || dx < -400 || dx > 400) {
            unit.body.detach();
        } else {
            unit.body.attach(block, p->position.z, p->layer);
        }
    }
}

static void draw(bool active, float z) {
    if(!active || !level() || !Renderer::instance())return;
    auto* room = StageInfo::instance();
    auto* camera = BgScrollMgr::instance();
    if(!room || room->area || !camera)return;
    unsigned used = 0;
    for(unsigned i = 0; i < count && used < 4; ++i) {
        const auto& block = blocks[i];
        const auto& state = units[i].trigger;
        const float dx = block.centerX() - camera->screenCenterX;
        const float dy = block.centerY() - camera->screenCenterY;
        if(state.phase == Trigger::Spent || block.zone != room->zone ||
           dx < -250 || dx > 250 || dy < -180 || dy > 180)continue;
        auto& pair = models[used++];
        for(unsigned j = 0; j < 2; ++j) {
            auto& item = pair[j];
            const auto& mesh = parts[j];
            if(!item.prepare(mesh.name, mesh.bytes, mesh.count))continue;
            const auto& src = pose[time][j];
            Mtx34 matrix;
            for(unsigned r = 0; r < 3; ++r) {
                for(unsigned k = 0; k < 3; ++k)
                    matrix.rows[r][k] = src[4*r+k] * (1.f/4096);
                matrix.rows[r][3] = src[4*r+3] * (1.f/256) * state.scale();
            }
            matrix.rows[0][3] += block.centerX();
            matrix.rows[1][3] += block.centerY();
            matrix.rows[2][3] += z - 12.f;
            item.submit(matrix, state.scale());
        }
    }
}
} // namespace wii_cloud

// Gold retains the coin cloud and the exact coin projectile bookkeeping,
// but the retail launch switch looks only at the global Gold Ring timer.
// Select that path solely for a child of a cloud released by one of our
// blocks. The separate Spiny Lakitu in 4-5 remains unchanged.
namespace wii_cloud {
static bool coinCarrier(ActorBase* a) {
    if(!a || a->profileId != ProfileId::JugemBody || !(a->spriteData1 & 2) || !level())return false;
    auto* parent = a->getParent();
    if(!parent || parent->profileId != ProfileId::JugemCloudCoin)return false;
    for(const auto& unit : units)
        if(unit.cloud == parent->getId().getValue())return true;
    return false;
}
using HandAction = void(*)(ActorBase*);
}

mw_bl(0x0043dafc)
void wiiCloudChoose(ActorBase* a) {
    if(!wii_cloud::coinCarrier(a)) {
        reinterpret_cast<wii_cloud::HandAction>(0x0043e244)(a);
        return;
    }
    reinterpret_cast<wii_cloud::HandAction>(0x0043e524)(a);
#ifdef TWIN_DEBUG
    campaign::trace("cloud coin", a->getId().getValue(), int(a->position.x), int(-a->position.y));
#endif
}

mw_bl(0x0043f478)
void wiiCloudThrow(ActorBase* a) {
    reinterpret_cast<wii_cloud::HandAction>(0x0043da0c)(a);
    if(!wii_cloud::coinCarrier(a))return;
    // The dispatch writes the normal Spiny type after the in-hand call.
    // Match the real projectile type before next frame's hand/throw update.
    auto* data = reinterpret_cast<u8*>(a);
    const auto id = *reinterpret_cast<const int*>(data + 0x1138);
    if(id == -1)return;
    auto* mgr = CourseActorMgr::instance();
    auto* shot = mgr ? mgr->searchById(ActorUniqueID(id)) : nullptr;
    if(shot && shot->profileId == ProfileId::ActorCoinJump) {
        data[0x1171] = 1;
        data[0x114f] = 0;
    }
}
