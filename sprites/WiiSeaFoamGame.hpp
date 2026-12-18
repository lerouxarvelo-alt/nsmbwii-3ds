#pragma once
#include "WiiSeaFoam.hpp"
#include "WiiSeaFoamData.hpp"
#include "gfx/SimpleRenderer.h"
#include "gfx/AnimModelBase.h"
#include "collider/ActorCollisionCheck.h"
#include "player/PlayerModel.h"
#include "sead/seadMathCalcCommon.h"

namespace wii_sea_fx {

static bool supported() {
    const auto key = campaign::levelKey();
    if (!key) return false;
    const auto* room = StageInfo::instance();
    if (!room) return false;
    for (const auto& site : sites)
        if (key == site.key && room->area == site.area && room->zone == site.zone)
            return true;
    return false;
}

static void breathe(Field& field, unsigned frame, PlayerObject* p, unsigned id) {
    auto& breath = field.breath[id];
    if (!p || p->isDeleteRequested()) {
        breath.initialized = false;
        return;
    }
    // Gold BubbleControl tests the hip sensor, demo code and status 85.
    const bool swimming = p->isNowBgCross(BgCross::cWaterShallow) &&
        !reinterpret_cast<bool(*)(PlayerObject*, unsigned)>(0x004995e0)(p,4) &&
        !p->isStatus(PlayerStatus::c85);
    const auto& pos = p->position;
    if (!breath.ready(id,frame,swimming,pos.x,pos.y,pos.z) || !p->modelMgrPtr) return;

    auto* player = p->modelMgrPtr->model;
    if (!player || !player->bodyModel) return;
    const int face = player->getBoneIdx(int(BoneNames::cBoneFace1));
    if (face < 0) return;
    Mtx34 head;
    player->getBoneWorldTransformMatrix(&head,face);
    // Original mouth translations are relative to the animated face,
    // so breathing follows swimming, turns, suits and crouching.
    const float x = p->isLuigi ? 5.5f : 7.f;
    const float y = p->isLuigi ? -2.f : -1.f;
    const unsigned kind = p->powerup == Powerup::cSmall ? 2 :
                          p->powerup == Powerup::cMini ? 1 : 3;
    field.emit(kind,1,head.rows[0][3] + head.rows[0][0]*x + head.rows[0][1]*y,
                      head.rows[1][3] + head.rows[1][0]*x + head.rows[1][1]*y,id);
}

static void exhale(Field& field) {
    auto* checks = ActorCollisionCheckMgr::instance();
    if (!checks) return;
    // The same BGM cue as Pokey. Wii d_enemies 0x117340 arms a
    // ten-bubble burst for the urchin on each cue.
    auto* music = *reinterpret_cast<void**>(0x005e75f0);
    const bool cue = music && reinterpret_cast<bool(*)(void*)>(0x004adb44)(music);
    for (auto* n = checks->activeList.front(); n; n = n->next) {
        auto* check = n->obj;
        auto* a = check ? check->owner : nullptr;
        if (!a || check != &a->aCollisionCheck) continue;
        const bool urchin = a->profileId == ProfileId::Unira;
        if (!urchin && a->profileId != ProfileId::Pukupuku &&
            a->profileId != ProfileId::Togepuku) continue;
        if (a->isDeleteRequested() || !a->doExecute || !a->visible) continue;
        const unsigned count = field.enemies.pulse(a->getId().getValue(),urchin && cue);
        if (!count) continue;
        // All three profiles have an AnimModelBase pointer after the
        // Enemy fields. Fetch the current mouth by name, as the 3DS
        // skeleton can include extra child joints compared with the Wii.
        auto* model = *reinterpret_cast<AnimModelBase**>(reinterpret_cast<u8*>(a)+0x1060);
        auto* rig = model ? model->getGfxWrapper() : nullptr;
        if (!rig || !rig->getModel()) continue;
        const int index = rig->getBoneIdx("mouth");
        const int root = rig->getBoneIdx("skl_root");
        Mtx34 lip, pivot;
        if (index < 0 || root < 0 || !rig->getBoneLocalTransformMatrix(lip,index) ||
            !rig->getBoneLocalTransformMatrix(pivot,root)) continue;
        const auto& transform = rig->getTransform();
        const auto& scale = transform.Scale();
        const Point origin = mouth(pivot.rows,transform.TransformMatrix().rows,
            {lip.rows[0][3],lip.rows[1][3],lip.rows[2][3]},
            {scale.x,scale.y,scale.z});
        // Discard an unposed model on its first visible tick.
        const float dx = origin.x - a->position.x, dy = origin.y - a->position.y;
        if (dx*dx + dy*dy > 32.f*32.f) continue;
        field.emit(!urchin && a->scale.x > 1.f ? 2 : 1,count,origin.x,origin.y);
    }
}

static void vents(Field& field, unsigned frame) {
    if (frame & 1) return;
    auto* manager = CourseActorMgr::instance();
    if (!manager) return;
    // The native bubble queue is fed every ninth tick. Read the live
    // mouths instead to preserve the two-per-even-frame Wii cadence.
    const auto& profile = ProfileId::WaterStream;
    auto* a = manager->searchByProfileId(profile);
    for (unsigned i = 0; a && i < 32; ++i, a = manager->searchByProfileId(profile,a)) {
        if (a->isDeleteRequested()) continue;
        const auto* bytes = reinterpret_cast<const u8*>(a);
        // 0x1078 is event suppression. 0x107c contains the ID of an
        // Urchin resting on the mouth, or the invalid native actor ID.
        const bool closed = bytes[0x1078] || *reinterpret_cast<const u32*>(bytes+0x107c) != ~0u;
        field.vent(frame,a->spriteData1 & 3u,closed,a->position.x,a->position.y);
    }
}

static void update(Field& field, unsigned frame, TileMgr* tile, BgScrollMgr* camera) {
    auto* players = PlayerMgr::instance();
    if (players) for (unsigned i=0; i<2; ++i)
        breathe(field,frame,players->getPlayer(i),i);

    // Forward the underwater contact events. The native controller
    // remains in charge of consuming its queue and any Gold-only events.
    for (unsigned i=0; i<200; ++i) {
        const unsigned kind = tile->waterStream_3BC[i];
        if (kind && kind < jetFirst && !tile->waterStream_FEC[i])
            field.emit(kind,tile->waterStream_404[i],tile->waterStreamXPos[i],tile->waterStreamYPos[i]);
    }
    exhale(field);
    vents(field,frame);
    field.update(camera->screenTop,tile->liquidLevel,[](unsigned phase) {
        return sead::Mathf::sinIdx(phase << 16);
    });
}

// 1-4 never has more than four visible vents (38 bubbles per vent).
// Keep all 500 physics slots and allocate the renderer only in these rooms.
constexpr unsigned maxVisible = 224;
static_assert(sizeof(mapIA8)==64*64*2,"t317 IA8 map");

struct Scene {
    // Allocate at 128-byte alignment with the texture first. Keep the
    // regular Gold scalar delete ABI by avoiding an over-aligned type.
    u32 pixels[64*64];
    Field field;
    SimpleRenderer renderer;
    u32 owner;
    unsigned frame;
    float depth;
    bool active;

    void init(sead::Heap* heap) {
        // The Wii draw routine interpolates GX TEV register 2 to 1 by
        // intensity. Expand once to PICA RGBA8 without dropping alpha.
        for (unsigned i=0; i<64*64; ++i) {
            const unsigned t = mapIA8[2*i+1];
            u32 c = mapIA8[2*i];
            for (unsigned k=0; k<3; ++k)
                c |= ((light[k]*t+shade[k]*(255-t)+127)/255) << (24-k*8);
            pixels[i] = c;
        }
        sead::TextureCtrGR page;
        page.width = page.height = 64;
        page.physicalAddr = nngxGetPhysicalAddr(pixels);
        page.format = 0;
        page.maxLodLevel = 0;
        renderer.initialize(heap,page,maxVisible);
        renderer.setRenderLayer(SimpleRenderer::RenderLayer::cTranslucent);
        active = false;
    }

    void tick(ActorBase* controller, unsigned now, TileMgr* tile, BgScrollMgr* camera) {
        const u32 id = controller->getId().getValue();
        if (active && owner == id && now == frame) return;
        if (!active || owner != id || now < frame) field.reset();
        owner = id;
        active = true;
        frame = now;
        depth = controller->position.z;
        update(field,frame,tile,camera);
    }

    void draw(BgScrollMgr* camera) {
        renderer.swapBuffers();
        unsigned count = 0;
        for (const auto& drop : field.drops) {
            if (!drop.type) continue;
            const float x=drop.x, y=drop.y, z=depth;
            if (x<camera->screenLeft-7 || x>camera->screenRight+7 ||
                y<camera->screenBottom-7 || y>camera->screenTop+7) continue;
            const unsigned phase = unsigned(drop.phase) << 18;
            const Point r = drop.size(sead::Mathf::sinIdx(phase),sead::Mathf::cosIdx(phase));
            renderer.setColor(sead::Color4f(1,1,1,drop.alpha/255.f));
            // GX top, right, bottom, left -> Gold BL, BR, TL, TR.
            renderer.drawQuad(Vec3f(x-r.x,y,z),Vec3f(x,y-r.y,z),
                              Vec3f(x,y+r.y,z),Vec3f(x+r.x,y,z),
                              Vec2f(.5f/64,.5f/64),Vec2f(63.f/64,63.f/64),z);
            if (++count == maxVisible) break;
        }
        if (count) renderer.draw();
    }
};

static Scene* scene;
static QuadStorage seaBuffers;

static void clear() {
    if (scene) {
        dynamicgfx::finishDraws();
        delete scene;
        scene = nullptr;
        seaBuffers.release();
    }
}

static void tick(ActorBase* controller) {
    auto* camera = BgScrollMgr::instance();
    auto* tile = TileMgr::instance;
    auto* stage = ScCourse::instance();
    if (!supported() || !camera || !stage || !tile ||
        tile->liquidType != TileMgr::LIQUID_TYPE_WATER) {
        if (scene) scene->active = false;
        return;
    }
    if (!scene) {
        auto* mgr = sead::HeapMgr::instance();
        auto* heap = mgr ? mgr->getCurrentHeap() : nullptr;
        // Two vertex buffers, indices, 64x64 map and particle pool.
        if (!heap || heap->getMaxAllocatableSize(128) < sizeof(Scene)+maxVisible*340+4096) return;
        scene = new(heap,128) Scene;
        if (!scene) return;
        auto* streams=seaBuffers.open(maxVisible);
        if (!streams) {
            delete scene;
            scene=nullptr;
            return;
        }
        scene->init(streams);
    }
    scene->tick(controller,stage->getTicks(),tile,camera);
}

static bool active() { return scene && scene->active && supported() && BgScrollMgr::instance(); }

mw_bl(0x002907d4)
bool bubblePlayer(ActorBase* controller) {
    tick(controller);
    return reinterpret_cast<bool(*)(ActorBase*)>(0x0028f0bc)(controller);
}

mw_bl(0x002905f0)
void bubbleDraw(void* geometry) {
    if (active()) scene->draw(BgScrollMgr::instance());
    else reinterpret_cast<void(*)(void*)>(0x002a90c0)(geometry);
}

mw_bl(0x00250284)
void streamDraw(void* manager, void* model) {
    if (!active()) reinterpret_cast<void(*)(void*,void*)>(0x00429a1c)(manager,model);
}
} // namespace wii_sea_fx
