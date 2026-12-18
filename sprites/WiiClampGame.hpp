#pragma once
#include "WiiItem.hpp"
#include "WiiClamp.hpp"
#include "WiiClampData.hpp"

namespace wii_clamp {
using campaign_item::ItemModel;
static constexpr unsigned count = sizeof(sites) / sizeof(*sites);
static_assert(count == 13, "Missing Wii Clampy sites");
static_assert(sizeof(frames) / sizeof(*frames) == 301, "Incomplete Clampy animation");
static bool relevant(unsigned key) { return key == 0x0104 || key == 0x0401; }
static void fetch(ResourceMgr* mgr) {
    if(!relevant(campaign::levelKey()))return;
    for(const auto& mesh : meshes)ItemModel::load(mgr, mesh.name, mesh.file);
}
static void unload(ResourceMgr* mgr) {
    for(const auto& mesh : meshes)ItemModel::release(mgr, mesh.name);
}

struct Bed {
    alignas(ActorBase) unsigned char base[sizeof(ActorBase)];
    alignas(RectCollider) unsigned char shape[sizeof(RectCollider)];
    ActorBase* owner;
    RectCollider* rect;
    unsigned height;
    void detach() {
        if(!rect)return;
        auto* mgr = ActorBgCollisionMgr::instance();
        if(mgr && mgr->activeListContains(*rect))mgr->removeFromList(*rect);
        rect->~RectCollider();
        rect = nullptr;
        owner->~ActorBase();
        owner = nullptr;
    }
    void update(const Vec3f& at, unsigned layer, unsigned h) {
        auto* mgr = ActorBgCollisionMgr::instance();
        if(!mgr)return;
        if(rect && height != h)detach();
        if(rect) {
            if(owner->position.y != at.y) {
                owner->lastPosition = owner->position;
                owner->position = at;
                rect->execute();
            }
            return;
        }
        auto& packet = *reinterpret_cast<ActorBase::CreateInfo* volatile*>(0x005e2cb8);
        auto* original = packet;
        packet = nullptr;
        owner = ::new(base) ActorBase();
        packet = original;
        owner->position = owner->lastPosition = at;
        owner->layer = layer;
        height = h;
        const float half = h * .5f;
        RectCollider::Info info = {
            Vec2f(0,half), Vec2f(28,half), Vec2f(-28,half), Vec2f(28,-half), 0
        };
        rect = ::new(shape) RectCollider();
        rect->setup(owner, info);
        rect->setType(BgCollision::TYPE_SOLID);
        mgr->addToList(*rect);
    }
};

// Real Gold coin and 1-Up actors provide collection effects, points, life
// limits and counters. Retain only IDs. A collected prize never reappears.
struct Prize {
    int id;
    bool present, taken;
    void close(bool checkCollection) {
        if(!present)return;
        auto* mgr = CourseActorMgr::instance();
        auto* a = mgr ? mgr->searchById(ActorUniqueID(id)) : nullptr;
        if(a && !a->isDeleteRequested())a->requestDelete();
        else if(checkCollection)taken = true;
        present = false;
    }
    void offer(const Site& site, const Vec3f& at, unsigned layer) {
        if(taken)return;
        auto* mgr = CourseActorMgr::instance();
        if(!mgr)return;
        if(!present) {
            ActorBase* a = nullptr;
            if(site.coins()) {
                ActorBase::CreateInfo info{};
                info.profileId = ProfileId::ActorCoin;
                info.actorInfo = reinterpret_cast<ActorInfo*>(0x00578f20);
                info.position = at;
                info.layer = layer;
                a = mgr->create(&info);
            } else if(auto* items = ItemMgr::instance()) {
                constexpr auto behavior = ItemBase::SpawnBehavior::cInPlace;
                a = items->createItem(at, s64(unsigned(behavior)) << 24, ItemType::c1UpKinoko);
            }
            if(!a)return;
            id = a->getId().getValue();
            present = true;
#ifdef TWIN_DEBUG
            campaign::trace("clam prize", site.x, id, int(at.x), int(-at.y));
#endif
            return;
        }
        auto* a = mgr->searchById(ActorUniqueID(id));
        if(!a || a->isDeleteRequested()) {
            taken = true;
            present = false;
#ifdef TWIN_DEBUG
            campaign::trace("clam collect", site.x, id, int(at.x), int(-at.y));
#endif
            return;
        }
        if(!a->isActorActive())return;
        a->lastPosition = a->position;
        a->position = at;
        a->speed.x = a->speed.y = 0;
    }
};

struct Unit {
    Cycle cycle;
    Bed bed;
    Prize reward[prizesPerShell];
    bool caught;
    void leave() {
        bed.detach();
        for(auto& item : reward)item.close(false);
        caught = false;
    }
    void prizes(const Site& site, float z, unsigned layer) {
        if(!cycle.accessible()) {
            for(auto& item : reward)item.close(true);
            return;
        }
        const Pose& pose = frames[cycle.frame()];
        const float x = site.origin() + pose.tongueX * (1.f/256);
        const float y = cycle.y + pose.tongueY * (1.f/256);
        if(site.coins()) {
            reward[0].offer(site, Vec3f(x - 8, y + 6, 500.f), layer);
            reward[1].offer(site, Vec3f(x + 8, y + 6, 500.f), layer);
        } else reward[0].offer(site, Vec3f(x, y, z), layer);
    }
    void sink(const Site& site) {
        const float x = site.origin();
        if(game.tile(x,cycle.y-.5f) == ice::Tile::Solid) {
            cycle.y = -16.f * int((.5f-cycle.y) / 16.f);
            cycle.enter(Cycle::Shut);
            spawnEffect(BR_Mr_LandWaterSmoke_s, Vec3f(x,cycle.y,game.z));
        } else if(cycle.y < site.base() - 384)cycle.enter(Cycle::Gone);
    }
    bool bite(PlayerObject* p, const Site& site, bool blocked) {
        if(blocked || p->starTimer || p->powerup == Powerup::cMega) {
            caught = false;
            return false;
        }
        const float dx = p->position.x - site.origin();
        if(!caught && !p->invulnTimer && cycle.closingOn(dx, p->position.y)) {
            caught = true;
#ifdef TWIN_DEBUG
            campaign::trace("clam caught", site.x, cycle.age, int(p->position.x), int(-p->position.y));
#endif
        }
        if(!caught)return false;
        // Keep the swimmer tucked inside between the snap and the recoil.
        // Executing damage once lets Gold handle shrinking and invincibility.
        if(cycle.phase != Cycle::Closing) {
            caught = false;
            p->position.y = cycle.y + 41;
            p->setDamage(nullptr, DamageType::cNormal);
#ifdef TWIN_DEBUG
            campaign::trace("clam hurt", site.x, p->invulnTimer, int(p->position.x), int(-p->position.y));
#endif
            return false;
        }
        p->position.x -= dx * .18f;
        p->position.y = cycle.y + 24.f;
        p->speed.x = p->speedX = p->speed.y = 0;
        return true;
    }
};

static Unit units[count];
static ItemModel models[modelRows][5];

static void clear() {
    for(auto& unit : units) {
        unit.bed.detach();
        unit.cycle = {};
        unit.caught = false;
        for(auto& prize : unit.reward)prize = {};
    }
    for(auto& row : models)for(auto& item : row)item.clear();
}

static View viewport(const BgScrollMgr* camera) {
    return {camera->screenLeft, camera->screenRight, camera->screenBottom, camera->screenTop};
}

static bool tick(PlayerObject* p, bool blocked) {
    const unsigned key = campaign::levelKey();
    if(!relevant(key))return false;
    auto* room = StageInfo::instance();
    if(!room || room->area != 1)return false;
    // The 496-unit reef camera can lead the swimmer and see a clam
    // beyond the old player-centered update and reward windows.
    auto* camera = key == 0x0104 ? BgScrollMgr::instance() : nullptr;
    bool holding = false;
    for(unsigned i = 0; i < count; ++i) {
        auto& unit = units[i];
        auto& cycle = unit.cycle;
        const auto& site = sites[i];
        if(site.key != key)continue;
        const float dx = site.origin() - p->position.x;
        const bool edge = camera && viewport(camera).near(site.origin(), View::shellPadding);
        if(room->zone != site.zone || (!edge && (dx < -344 || dx > 344)) ||
           cycle.phase == Cycle::Gone) {
            unit.leave();
            continue;
        }
        const auto previous = cycle.phase;
        if(previous == Cycle::Dormant)cycle.start(site);
        else cycle.tick();
        if(cycle.phase == Cycle::Sinking)unit.sink(site);
        if(cycle.phase == Cycle::Gone) {
            unit.leave();
            continue;
        }
        const Vec3f origin(site.origin(), cycle.y, p->position.z);
        if(previous != cycle.phase) {
#ifdef TWIN_DEBUG
            campaign::trace("clam step", site.x, cycle.phase, int(-cycle.y), int(p->position.x));
#endif
#if TWIN_AMBIENT
            if(dx >= -222 && dx <= 222 && cycle.phase == Cycle::Closing)
                playSfx(wii_ambient::ClampClose, origin, false);
#endif
        }
#if TWIN_AMBIENT
        if(dx >= -222 && dx <= 222 && cycle.phase == Cycle::Opening && cycle.age == 63)
            playSfx(wii_ambient::ClampOpen, origin, false);
#endif
        if(unit.bite(p, site, blocked))holding = true;
        const unsigned height = cycle.wide() || unit.caught ? 24 : 40;
        unit.bed.update(origin, p->layer, height);
        // Both Wii attack callbacks test for player type before doing
        // anything. Only the solid base and shut lid stop a projectile.
        const ice::Box solid{origin.x, origin.y, 28, float(height)};
        for(auto& shot : sim.shots)if(shot.life && shot.body.touches(solid)) {
            shot.life = 0;
            game.pop(shot.body);
#ifdef TWIN_DEBUG
            campaign::trace("clam ice", site.x, height, int(shot.body.x), int(-shot.body.y));
#endif
        }
        const bool prizeVisible = camera && viewport(camera).near(origin.x, View::prizePadding);
        if(prizeVisible || (dx >= -230 && dx <= 230))unit.prizes(site, origin.z, p->layer);
        else for(auto& item : unit.reward)item.close(false);
    }
    return holding;
}

static void draw(bool active, float z) {
    const unsigned key = campaign::levelKey();
    if(!active || !relevant(key) || !Renderer::instance())return;
    auto* room = StageInfo::instance();
    auto* camera = BgScrollMgr::instance();
    if(!room || room->area != 1 || !camera)return;
    unsigned used = 0;
    for(unsigned i = 0; i < count && used < modelRows; ++i) {
        const auto& cycle = units[i].cycle;
        const auto& site = sites[i];
        if(site.key != key || site.zone != room->zone ||
           cycle.phase == Cycle::Dormant || cycle.phase == Cycle::Gone)continue;
        const float dx = site.origin() - camera->screenCenterX;
        const float dy = cycle.y - camera->screenCenterY;
        if(key == 0x0104) {
            if(!viewport(camera).shows(site.origin(), cycle.y))continue;
        } else if(dx < -225 || dx > 225 || dy < -205 || dy > 150)continue;
        const auto& pose = frames[cycle.frame()];
        auto& row = models[used++];
        for(unsigned j = 0; j < 5; ++j) {
            const auto& part = meshes[j > 2 ? j-1 : j];
            auto& item = row[j];
            if(!item.prepare(part.name, part.bytes, part.count))continue;
            const auto* src = pose.bone[j];
            Mtx34 matrix;
            for(unsigned r = 0; r < 3; ++r) {
                for(unsigned k = 0; k < 3; ++k)
                    matrix.rows[r][k] = src[4*r+k] * (1.f/4096);
                matrix.rows[r][3] = src[4*r+3] * (1.f/256);
            }
            matrix.rows[0][3] += site.origin();
            matrix.rows[1][3] += cycle.y;
            matrix.rows[2][3] += units[i].caught ? z + 30.f : 448.f;
            // Offset the two eyes along their own forward axis. The eyes
            // face away from the player when the upper shell flips open.
            if(j == 2 || j == 3)matrix.rows[2][3] += 14.f * matrix.rows[2][0];
            item.submit(matrix);
        }
    }
}
} // namespace wii_clamp
