#pragma once
// Both adapters share LiftRideVmove. Keep one call site per native method
// even if both features are installed. Other lifts keep the Gold code path.
mw_bl(0x0029c76c)
void wiiLiftUpdate(void* machine) {
    auto* lift=reinterpret_cast<ActorBase*>(static_cast<u8*>(machine)-0xfd8);
#if TWIN_PALMS
    int n=wii_palms::index(lift);
    if(n>=0) {wii_palms::update(lift,n);return;}
#endif
#if TWIN_GEYSERS
    if(auto* s=wii_geyser::lookup(lift)) {wii_geyser::update(lift,*s);return;}
#endif
    reinterpret_cast<void(*)(void*)>(0x001387b0)(machine);
}

mw_bl(0x0029c404)
void wiiLiftDraw(void* renderer) {
    auto* lift=reinterpret_cast<ActorBase*>(static_cast<u8*>(renderer)-0xfec);
#if TWIN_PALMS
    int n=wii_palms::index(lift);
    if(n>=0) {wii_palms::draw(lift,n);return;}
#endif
#if TWIN_GEYSERS
    if(auto* s=wii_geyser::lookup(lift)) {wii_geyser::draw(lift,*s);return;}
#endif
    reinterpret_cast<void(*)(void*)>(0x0033cd0c)(renderer);
}
