#pragma once
#include "AtlasCanvas.hpp"
#include "WiiFlora.hpp"
#include "WiiFloraData.hpp"

namespace wii_flora {
static constexpr wchar_t sheet[]=L"rom:/Demo/Sheets/Meadow.bin";
static AtlasCanvas<32,8,sheet,32> canvas;
static_assert(sizeof(blooms)/sizeof(*blooms)==2 && sizeof(lawn)/sizeof(*lawn)==4,
              "Unexpected 1-4 entrance inventory");
static Motion motion;
static unsigned last;
static bool live;

static void clear() {
    canvas.close();
    live=false;
}
static void quad(unsigned cell,const Quad& q,float z) {
    if(canvas.issued>=8 || cell>=7)return;
    const auto pt=[z](Point p){return Vec3f(p.x,p.y,z);};
    canvas.renderer->drawQuad(pt(q.bottomLeft),pt(q.bottomRight),
                              pt(q.topLeft),pt(q.topRight),canvas.uv(cell),
                              Vec2f(31.f/256,31.f/32),z);
    ++canvas.issued;
}
static void draw(unsigned frame) {
    const auto key=campaign::levelKey();
    if(key!=0x104)return;
    auto* info=StageInfo::instance();
    if(!info || !active(key,info->area,info->zone) || !canvas.begin())return;
    if(!live) {
        live=true;
        motion.reset();
        last=frame;
    }
    if(last!=frame) {
        last=frame;
        // Same native clock as the actor-coin controller, usable without it.
        auto* state=*reinterpret_cast<void**>(0x005e75f0);
        const bool beat=state && reinterpret_cast<unsigned(*)(void*)>(0x004adb00)(state);
        const bool cue=state && reinterpret_cast<unsigned(*)(void*)>(0x004adb44)(state);
        motion.advance(beat,cue);
    }
    canvas.color();
    for(unsigned i=0;i<4;++i)quad(lawn[i].cell,motion.grass(lawn[i],i),-204.f);
    for(unsigned i=0;i<2;++i) {
        Quad stem,head;
        motion.flower(blooms[i],i,stem,head);
        quad(4,stem,-202.f);
        quad(blooms[i].cell,head,-200.f);
    }
    canvas.finish();
}
} // namespace wii_flora
