#pragma once
// Force the native path lookup for marked block children only. The game
// treats ordinary t101/t204 as rotational children, hardcoded type four.
namespace wii_rail {
constexpr unsigned marker=0x57420000u;
constexpr bool room(unsigned key) {
    return key==0x0105 || key==0x0703 || key==0x0905;
}

// The item is spawned while the block is recoiling. Only accept the
// exact tagged child under that reward. Never infer a drop from a room
// or from the initial location of a moving block.
static bool propeller(unsigned key,unsigned area,const Vec3f& pos) {
    if(area || (key!=0x0105 && key!=0x0703))return false;
    auto* mgr=CourseActorMgr::instance();
    if(!mgr)return false;
    constexpr auto id=ProfileId::ActorBlockHatenaPairChild;
    auto* a=mgr->searchByProfileId(id);
    for(unsigned i=0;a && i<32;++i,a=mgr->searchByProfileId(id,a)) {
        if(a->spriteData2!=(marker|0x0402) || a->isDeleteRequested())continue;
        if(a->position.x==pos.x && a->position.y==pos.y)return true;
    }
    return false;
}
}

mw_bl(0x002de098)
unsigned wiiBlockMotion(void* state,unsigned motion) {
    auto* block=reinterpret_cast<ActorBase*>(static_cast<u8*>(state)-0x12fc);
    if(motion==4 && (block->spriteData2&0xffff0000u)==wii_rail::marker &&
       wii_rail::room(campaign::levelKey()))motion=3;
    return reinterpret_cast<unsigned(*)(void*,unsigned)>(0x002a015c)(state,motion);
}
