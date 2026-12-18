#pragma once
// d_basesNP, USA revision 2. daObjYashi::create (11f500), the three
// ride lines (11f0f0), and normal / hip-drop reactions (11f660).
namespace wii_palms {
constexpr unsigned tag=0x504d0000;
constexpr unsigned maxTrees=32, modelSlots=8;
inline bool relevant(unsigned key) {
    switch(key) {
    case 0x202: case 0x203: case 0x204: case 0x205: case 0x224:
    case 0x403: case 0x404: case 0x405: case 0x424: case 0x902:return true;
    default:return false;
    }
}
inline float drop(float x) {
    if(x<0)x=-x;
    return x<=16.f?0:x-16.f;
}
// Clip frames are source ticks. The wait loop repeats after 60 ticks.
// Both impact clips run once, then the wait loop starts again.
struct Motion {
    unsigned short frame;
    unsigned char cooldown;
    bool occupied;
    bool advance(bool standing,bool pound) {
        if(++frame==60 || frame==107 || frame>=154)frame=0;
        if(cooldown)--cooldown;
        bool strike=standing && pound && !cooldown;
        if(strike || (standing && !occupied)) {
            frame=strike?107:60;
            cooldown=4;
            occupied=true;
            return true;
        }
        occupied=standing;
        return false;
    }
};
} // namespace wii_palms
