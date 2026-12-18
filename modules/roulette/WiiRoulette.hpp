#pragma once

// RouletBlock asks for the standard Fire Flower at one model lookup. All
// three course variants keep that resource's internal model name and draw
// transforms, so only the selected item slot needs a replacement resource.
namespace wii_roulette {
static bool ownsIce;

static void fetch(ResourceMgr* mgr) {
#if TWIN_ICE
    const unsigned key=campaign::levelKey();
    auto* stage=StageInfo::instance();
    if(!mgr || !key || !stage || stage->mode)return;
    for(const auto& e:wii_rewards::wheels) {
        if(e.stage>key)break;
        if(e.stage!=key || e.area!=stage->area || e.form!=outfit::Ice)continue;
        if(mgr->getResource("WheelIce"))return;
        ownsIce=mgr->loadFile2("Item/WheelIce",NN_GX_MEM_FCRAM,NN_GX_MEM_FCRAM,
            NN_GX_MEM_FCRAM,false,*reinterpret_cast<const sead::SafeString*>(0x006032f0));
        return;
    }
#endif
}

static void unload(ResourceMgr* mgr) {
    if(ownsIce && mgr && mgr->getResource("WheelIce"))mgr->unloadFile("Item/WheelIce");
    ownsIce=false;
}

static const char* variant(const ActorBase* wheel) {
    const unsigned key=campaign::levelKey();
    auto* stage=StageInfo::instance();
    if(!key || !stage || stage->mode || !wheel || wheel->profileId!=ProfileId::RouletBlock)
        return nullptr;
    const auto& pos=wheel->position;
#ifdef TWIN_DEBUG
    campaign::trace("roulette",key,stage->area,unsigned(pos.x),unsigned(-pos.y));
#endif
    for(const auto& e:wii_rewards::wheels) {
        if(e.stage>key)break;
        if(e.stage!=key || e.area!=stage->area ||
           e.x!=pos.x || e.y-9!=-pos.y)continue;
        if(e.form==outfit::Ice && TWIN_ICE)return "WheelIce";
        if(e.form==outfit::Penguin && TWIN_PENGUIN)return prize::Item::key(0);
        if(e.form==outfit::Propeller && TWIN_PROPELLER)return prize::Item::key(1);
    }
    return nullptr;
}

extern "C" __attribute__((used,noinline))
Resource* twinWheelModel(ResourceMgr* mgr,const sead::SafeString& name,const ActorBase* wheel) {
    if(!mgr)return nullptr;
    auto* replacement=variant(wheel);
    if(replacement) {
        auto* alt=mgr->getResource(replacement);
        if(alt && alt->binaryData)return alt;
    }
    return mgr->getResource(name);
}

// US Gold RouletBlock::create stores this in r5 through the I_fireflower
// lookup. Pass it as the third argument and leave the original LR intact.
mw_bl(0x00247CEC)
__attribute__((naked)) Resource* lookup(ResourceMgr*,const sead::SafeString&) {
    asm("mov r2, r5\nb twinWheelModel");
}
}
