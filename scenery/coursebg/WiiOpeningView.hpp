#pragma once
#include "course/DistantViewMgr.h"
#include "course/Course.h"

namespace opening_view {
// USA Gold embeds a FixedSafeString<32> at 0x1D4 and its inline text at 0x1E0.
static bool named(DistantViewMgr* view, const char* name) {
    if (!view) return false;
    auto* slot = reinterpret_cast<const char*>(view) + 0x1E0;
    while (*name && *slot == *name) { ++slot; ++name; }
    return !*slot && !*name;
}

static bool pasture(DistantViewMgr* view) {
    return named(view,"WField") || named(view,"WCloud");
}

static bool shore(DistantViewMgr* view) {
    return named(view,"WShore") || named(view,"WIslet");
}

static bool reef(DistantViewMgr* view) {
    return named(view,"WReefs") || named(view,"WAtoll");
}

static bool skyIslands(DistantViewMgr* view) {
    return named(view,"WSky") || named(view,"WAir");
}

static bool customCourse(unsigned key) {
    return (key >= 0x101 && key <= 0x106) || key == 0x116 || key == 0x118;
}

static float camera() {
    auto* view = DistantViewMgr::instance();
    if (named(view,"WBrickCourt")) return 1.29f;
    if (named(view,"WCastleFire")) {
        auto* speed = reinterpret_cast<float*>(reinterpret_cast<unsigned char*>(view)+0x2D4);
        constexpr float rate[] = {.8125f,.8125f,.875f,.75f,.875f};
        for (int j=0;j<5;++j) speed[2*j]=speed[2*j+1]=rate[j];
        return 1.55f;
    }
    if (named(view,"WKeep")) {
        auto* speed = reinterpret_cast<float*>(reinterpret_cast<unsigned char*>(view)+0x2D4);
        for (int j=0;j<6;++j) speed[j]=1.f;
        return 1.55f;
    }
    if (named(view, "WStoneCourt")) return 1.29f;
    if (named(view, "WStone")) {
        // The first torch row travels about 73 pixels for every
        // 100 pixels of foreground motion during the ascent.
        auto* offsets = reinterpret_cast<float*>(
            reinterpret_cast<unsigned char*>(view) + 0x2D4);
        offsets[1] = .27f;
        return 1.55f;
    }
    if (skyIslands(view)) {
        // Each Wii cloud strip inherits its own Scroll bone. The main
        // area interpolates over five intervals, the vine room over six.
        constexpr float nearScale=59.f/56.f, farMotion=.125f*31.f/28.f;
        constexpr float mainMotion[] = {.175f*nearScale, farMotion,
            .2f*nearScale, .25f*nearScale, farMotion, .225f*nearScale, .15f*nearScale};
        constexpr float vineMotion[] = {nearScale/6.f, farMotion,
            .1875f*nearScale, .25f*nearScale, farMotion, 5.f*nearScale/24.f, 7.f*nearScale/48.f};
        const bool vine = named(view,"WAir");
        auto* data = reinterpret_cast<unsigned char*>(view);
        auto* offset = reinterpret_cast<float*>(data + 0x2D4);
        for (unsigned i=0; i<7; ++i) {
            offset[2*i] = offset[2*i+1] = 1.f-(vine ? vineMotion[i] : mainMotion[i]);
        }
        auto* sky = reinterpret_cast<float*>(data + 0x1878);
        for (unsigned i=0; i<4; ++i) {
            sky[4*i] = (vine ? 190.f : 181.f)/255.f;
            sky[4*i+1] = (vine ? 192.f : 220.f)/255.f;
            sky[4*i+2] = (vine ? 243.f : 239.f)/255.f;
        }
        return 1.55f;
    }
    if (reef(view)) return 1.55f;
    if (named(view, "WSix")) {
        // The vine room keeps the material scroll but its background
        // follows both axes of the camera exactly.
        auto* offset = reinterpret_cast<float*>(reinterpret_cast<unsigned char*>(view) + 0x2D4);
        for (unsigned i=0; i<14; ++i) offset[i]=1.f;
        return 1.55f;
    }
    if (named(view, "WDeep")) {
        if (campaign::levelKey() == 0x106) {
            // Same cave as the first bonus room. Move its two background
            // panels with the camera through the longer horizontal tunnel.
            auto* data = reinterpret_cast<unsigned char*>(view);
            auto* offset = reinterpret_cast<float*>(data + 0x2D4);
            auto* pos = reinterpret_cast<float*>(data + 0x244);
            for (unsigned i=0; i<4; ++i) offset[i] = 1.f;
            pos[0] = -33.32f; pos[1] = -12.144f;
            pos[3] = -27.16f; pos[4] = -10.032f;
        }
        return 1.55f;
    }
    // The 14-block girder spans 45% of the source view. The wider camera
    // must show its far end and the pipe ledge while the player boards it.
    if (named(view, "WVein")) return 1.55f;
    const bool entry = named(view, "WEntry");
    const bool plain = named(view, "WPlain");
    if (!entry && !plain && !shore(view) && !pasture(view) && !named(view, "WStart_Castle")) return 0;
    // Match the outdoor sky without tinting the HUD or the other stages.
    auto* sky = reinterpret_cast<float*>(reinterpret_cast<unsigned char*>(view) + 0x1878);
    for (unsigned i = 0; i < 4; ++i) {
        sky[4*i] = .385f;
        sky[4*i+1] = .765f;
        sky[4*i+2] = 1.f;
    }
    // The 224-unit entry bank needs a tighter view to keep its underside
    // hidden. The exit opens to the full width of the final girder.
    if (entry) return 1.15f;
    if (plain) return 1.55f;
    // The foreground flowers advance by 23.2 percent of the camera travel.
    auto* offsets = reinterpret_cast<float*>(reinterpret_cast<unsigned char*>(view) + 0x2D4);
    offsets[0] = offsets[2] = .768f;
    if (shore(view)) {
        offsets[4] = .8f;
        return 1.29f;
    }
    if (pasture(view)) {
        // The near hills travel one tile per five tiles of camera motion.
        offsets[4] = .8f;
        return 1.55f;
    }
    // Reveal the ordinary foreground ridge as the castle recedes.
    auto* layers = reinterpret_cast<float*>(reinterpret_cast<unsigned char*>(view) + 0x244);
    auto* scroll = BgScrollMgr::instance();
    if (scroll) {
        float t = (scroll->screenCenterX - 1060.f)/750.f;
        t = t > 1 ? 1 : t < 0 ? 0 : t;
        layers[4] = -40*(1-t);
    }
    return 1.55f;
}

// Redirect only this load of the noise mask in DistantViewMgr::load.
mw_bl(0x002E79A8)
void backdropTexture(void* texture, const sead::SafeString& path, int index,
                     unsigned region, sead::Heap* heap) {
    using Load = void (*)(void*, const sead::SafeString&, int, unsigned, sead::Heap*);
    auto load = reinterpret_cast<Load>(0x0045C328);
    auto* view = DistantViewMgr::instance();
    if ((campaign::levelKey() == 0x101 && named(view, "WStart_Castle")) ||
        (campaign::levelKey() == 0x103 && pasture(view)) ||
        (campaign::levelKey() == 0x104 && shore(view)) ||
        (campaign::levelKey() == 0x105 && skyIslands(view)) ||
        (campaign::levelKey() == 0x106 && (named(view,"WField") || named(view,"WSix"))) ||
        (campaign::levelKey() == 0x102 && (named(view, "WEntry") || named(view, "WPlain")))) {
        sead::SafeString clear("Model/Distant_View/dv_WClear.bctex");
        return load(texture, clear, index, region, heap);
    }
    return load(texture, path, index, region, heap);
}

// Native parallax normally waits for entry interpolation before copying the
// scroll center at 0x0021DF70. Sampling the same center during the iris
// prevents a 48-pixel jump of the castle. Leave the demo timer untouched.
mw_bl(0x0021DF78)
void bounds(BgScrollMgr* scroll) {
    auto* c = scroll->field_C4;
    const auto key = campaign::levelKey();
    if (customCourse(key) && c && c->eventTimer > 1 && c->elapsed <= 64) {
        auto* view = DistantViewMgr::instance();
        if (named(view, "WStone") || named(view, "WStart_Castle") || named(view, "WDeep") ||
            (key == 0x103 && (pasture(view) || named(view, "WVein"))) ||
            (key == 0x104 && (reef(view) || shore(view))) ||
            (key == 0x105 && skyIslands(view)) ||
            (key == 0x118 && (named(view,"WCastleFire") || named(view,"WBrickCourt") || named(view,"WKeep"))) ||
            (key == 0x106 && (named(view,"WField") || named(view,"WSix"))) ||
            (key == 0x102 && (named(view, "WVein") || named(view, "WEntry") || named(view, "WPlain")))) {
            using Center = void (*)(ZoomEtc*, Vec2f*);
            reinterpret_cast<Center>(0x004A47AC)(scroll->zoomEtcMgr, &scroll->unkViewMax);
        }
    }
    if (c && ((c->elapsed < 170 && key == 0x101) || key == 0x103)) {
        auto* stage = StageInfo::instance();
        if (stage && !stage->area && !stage->entrance &&
            named(DistantViewMgr::instance(), key == 0x101 ? "WStart_Castle" : "WField")) {
            float t = c->elapsed > 116 ? (c->elapsed - 116) / 54.f : 0.f;
            // The first double question block in 1-3 stays in view as
            // the camera widens, anchored at the left edge of its bank.
            float left = 672.f - 40.f*t;
            if (key == 0x103) {
                left = 340.f;
                if (auto* p = scroll->playerBound) {
                    const float x = p->info.leftPlayerBound;
                    if (x >= 256.f && x < 424.f) left = x - 84.f;
                }
            }
            if (scroll->viewBound.min.x < left) {
                float dx = left - scroll->viewBound.min.x;
                scroll->viewBound.min.x = left;
                scroll->viewBound.max.x += dx;
                scroll->unkViewMax.x += dx;
            }
        }
    }
    // Keep both starting cubes visible. After the opening, the player can
    // walk back to the left edge. The bonus entrance has its own fixed view.
    if (c && c->elapsed < 170 && ((key == 0x105 && named(DistantViewMgr::instance(), "WSky")) ||
        (key == 0x106 && named(DistantViewMgr::instance(), "WField")))) {
        auto* stage = StageInfo::instance();
        if (stage && !stage->area && !stage->entrance) {
            float t = c->elapsed > 116 ? (c->elapsed - 116) / 54.f : 0.f;
            auto& box = scroll->viewBound;
            const float dx = (key == 0x105 ? 466.f : 532.f) - 86.f*t - box.min.x;
            if (dx > 0.f) {
                box.min.x += dx;
                box.max.x += dx;
                scroll->unkViewMax.x += dx;
            }
        }
    }
    if (key == 0x105 && named(DistantViewMgr::instance(), "WSky")) {
        // Frame the landing faces at the bottom of the first jump.
        // Only offset the visible box, preserving Gold's tracking limits.
        auto& box = scroll->viewBound;
        const float dy = -28.8f;
        box.min.y += dy;
        box.max.y += dy;
        scroll->unkViewMax.y += dy;
    }
    // The 1-4 shallows measure 412 units across outdoors and 496
    // underwater. Split the taller 3DS aspect ratio above and below the
    // stage center. Only the entrance and the small alcove lock both axes.
    if (key == 0x104) {
        auto* view = DistantViewMgr::instance();
        if (reef(view) || shore(view)) {
            auto& box = scroll->viewBound;
            const auto& room = scroll->scrollableBound;
            const float dy = (room.min.y + room.max.y - box.min.y - box.max.y)*.5f;
            box.min.y += dy;
            box.max.y += dy;
            scroll->unkViewMax.y += dy;
            if (named(view,"WShore") || named(view,"WAtoll")) {
                const float dx = (room.min.x + room.max.x - box.min.x - box.max.x)*.5f;
                box.min.x += dx;
                box.max.x += dx;
                scroll->unkViewMax.x += dx;
            }
        }
    }
    // Hand off from the approach to the center of the five moving plinths.
    if (key == 0x118) {
        auto* view=DistantViewMgr::instance();
        if (named(view,"WBrickCourt")) {
            auto& box=scroll->viewBound;
            const float cx=(box.min.x+box.max.x)*.5f;
            const float stop=(cx>624.f)?672.f:((cx>480.f)?cx+(cx-480.f)/3.f:cx);
            const float dx=stop-cx;
            const float dy=-432.f-(box.min.y+box.max.y)*.5f;
            box.min.x+=dx;box.max.x+=dx;scroll->unkViewMax.x+=dx;
            box.min.y+=dy;box.max.y+=dy;scroll->unkViewMax.y+=dy;
            auto* bytes=reinterpret_cast<unsigned char*>(view);
            *reinterpret_cast<float*>(bytes+0x200)=512.f+.125f*(stop-672.f);
            *reinterpret_cast<float*>(bytes+0x20C)=-496.f;
            *reinterpret_cast<float*>(bytes+0x524)=-512.f;
        }
    }
    // Lock the entire 16-tile arena and the two side gaps in view.
    if ((key == 0x116 && named(DistantViewMgr::instance(), "WStoneCourt")) ||
        (key == 0x105 && named(DistantViewMgr::instance(), "WAir"))) {
        auto& box = scroll->viewBound;
        // Keep the entire sky room visible when entering or descending the vine.
        const float dx = (key == 0x105 ? 768.f : 672.f) - (box.min.x + box.max.x)*.5f;
        const float dy = (key == 0x105 ? -632.f : -432.f) - (box.min.y + box.max.y)*.5f;
        box.min.x += dx;
        box.max.x += dx;
        box.min.y += dy;
        box.max.y += dy;
        scroll->unkViewMax.x += dx;
        scroll->unkViewMax.y += dy;
    }
    // Keep both rising blocks on screen during the entrance widening.
    // Wii 1-Tower fixes the center line at x=640 (the 436 marker).
    if (key == 0x116 && named(DistantViewMgr::instance(), "WStone")) {
        auto& box = scroll->viewBound;
        float dx = 640.f - (box.min.x + box.max.x)*.5f;
        box.min.x += dx;
        box.max.x += dx;
        scroll->unkViewMax.x += dx;
        // Keep equal overscan above and below the Wii view while the
        // base plinth is visible. Follow ordinary vertical tracking above.
        const float rise = box.min.y - scroll->scrollableBound.min.y;
        const float margin = (box.max.x - box.min.x) * .0265f;
        if (rise < 96.f) {
            const float dy = rise < 0.f ? -margin-rise : -margin*(1.f-rise/96.f);
            box.min.y += dy;
            box.max.y += dy;
            scroll->unkViewMax.y += dy;
        }
    }
    // Both crystal rooms in 1-3 are 272 units high. Center the wider view
    // over their bounds so the 3DS sees the 16-unit ceiling and floor
    // overdraw evenly, with no exposed edge below the blue ledges.
    if ((key == 0x103 && named(DistantViewMgr::instance(), "WVein")) ||
        (key == 0x106 && named(DistantViewMgr::instance(), "WDeep"))) {
        auto& box = scroll->viewBound;
        const auto& room = scroll->scrollableBound;
        float extra = box.max.y - box.min.y - (room.max.y - room.min.y);
        if (extra > 0.f) {
            float dy = room.min.y - extra*.5f - box.min.y;
            box.min.y += dy;
            box.max.y += dy;
            scroll->unkViewMax.y += dy;
        }
    }
    reinterpret_cast<void (*)(BgScrollMgr*)>(0x0021D960)(scroll);
}

// Honor native camera transitions, including the flagpole zoom.
mw_bl(0x00456F48)
bool target(BgScrollMgr_C4* controller, float& current, float& destination) {
    const auto event = controller->zoomEventId;
    const bool entry = event == BgScrollMgr_C4::ZoomEvent::cEntryZoomOut;
    const auto key = campaign::levelKey();
    if (customCourse(key) && (entry || !static_cast<unsigned>(event))) {
        float view = camera();
        if (view > 1.f) {
            // Opening camera measured from the two block centers. Hold a
            // 410-unit field through the iris, then widen to 496 over 54
            // frames. This pan belongs to entrance 0, never the checkpoint.
            auto* stage = StageInfo::instance();
            if ((key == 0x101 || key == 0x103 || key == 0x105 || key == 0x106 || key == 0x116 || key == 0x118) && stage && !stage->area && !stage->entrance && !stage->zone &&
                controller->elapsed <= (key == 0x116 ? 209 : 170)) {
                float t = controller->elapsed > 116 ? (controller->elapsed - 116) / 54.f : 0.f;
                if (key == 0x116) {
                    t = controller->elapsed > 155 ? (controller->elapsed - 155) / 54.f : 0.f;
                }
                controller->maxZoom = view;
                current = destination = 1.28125f + t*(view - 1.28125f);
                return true;
            }
            destination = view;
            if (entry || controller->elapsed <= 64) {
                controller->maxZoom = current = view;
                return true;
            }
            if (controller->maxZoom < view) controller->maxZoom = view;
        }
    }
    return controller->zoomToEventTarget(current, destination);
}
}
