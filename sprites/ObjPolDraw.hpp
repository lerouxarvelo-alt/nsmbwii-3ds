#pragma once
// One shared draw hook for the Gold ObjPol family. Each feature handles
// its own authored placements. Stock actors retain Gold's renderer.
mw_bl(0x003dd584)
void twinObjPolDraw(void* renderer) {
    auto* actor=reinterpret_cast<ActorBase*>(static_cast<u8*>(renderer)-0xfe8);
#if TWIN_TOWER_BLOCKS
    if(wii_tower::draw(actor))return;
#endif
#if TWIN_PIPES
    auto* pipe=wii_pipe::lookup(actor);
    if(pipe && wii_pipe::draw(actor,*pipe))return;
#endif
    reinterpret_cast<void(*)(void*)>(0x0023f278)(renderer);
}
