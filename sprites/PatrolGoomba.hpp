#pragma once

// Rules for the second and third Goomba patrol arenas only. The first
// encounter already has the eight stock enemies placed by the source room.
namespace patrol_goomba {

constexpr unsigned tier(unsigned key, unsigned area) {
    return area || (key != 0x122 && key != 0x123) ? 0 : key - 0x120;
}

struct Body {
    float radius, halfHeight, side, foot, speed;
};
constexpr Body body(unsigned size) {
    // d_enemiesNP 0xC7080 and 0xB7A30. The drawing is slightly taller
    // than the active collision, and the foot sensors are narrower.
    return size == 3 ? Body{18,20,20,16,.125f} :
           size == 2 ? Body{14,12,16,12,.25f} : Body{8,8,7.5f,4,.5f};
}

struct Shell {
    float x,y,radius,height;
};
constexpr Shell iceBox(unsigned size,bool left) {
    // Type 3 uses ice_A2, 64 by 64. d_enemiesNP 0xC7660 / 0xB7F90
    // offset the ice by two pixels in each plane and scale its two axes.
    return {left?2.f:-2.f,-2.f,32.f*(size==3?.85f:.65f),64.f*(size==3?.87f:.67f)};
}

struct Birth {
    unsigned size;
    float x,y,vx,vy;
};
constexpr unsigned children(unsigned size, bool pound) {
    return size == 3 && pound ? 4 : size >= 2 ? 2 : 0;
}

static Birth child(unsigned size, bool pound, unsigned index) {
    // d_enemiesNP 0xC7520/0xC75C0 and 0xB7DC0/0xB7E50.
    // Launch velocities are from Born_Split1, Born_Split2 and Middle::Born.
    const float side = index & 1 ? -1.f : 1.f;
    if (size == 3 && !pound) return {2,side*9,0,side*.75f,3.5f};
    if (size == 3) return {1,side*8,index < 2 ? 16.f : 0.f,
                          side*(index < 2 ? .5f : 1.f),index < 2 ? 5.f : 4.f};
    if (pound) return {1,side*9,0,side*.5f,5};
    return {1,side*4,0,side*.5f,3};
}

// main.dol 0x80034910, 0x80034A48 and 0x80034B68 all select frame eight.
constexpr unsigned splitFrame = 8;
constexpr unsigned brakeFrames = 10;
constexpr float bounce(unsigned size) { return size == 2 ? .5f : .75f; }
enum Phase : unsigned char { Walk, Rise, Fall, Rebound, Brake, Press, Finished };
struct Unit {
    int id;
    unsigned short frame;
    unsigned char size;
    Phase phase;
    unsigned char age;
    bool pound;
    float vx;
    void start(int owner,unsigned initial) {
        id=owner; frame=0;
        size=static_cast<unsigned char>(initial);
        phase=Walk; age=0; pound=false; vx=0;
    }
    void born(const Birth& birth) {
        size=static_cast<unsigned char>(birth.size);
        phase=Rise; age=0; vx=birth.vx;
    }
    void press(bool hip) {
        if (phase==Press || phase==Finished) return;
        phase=Press; age=0; pound=hip;
    }
    bool release() {
        if (phase!=Press || ++age<splitFrame) return false;
        phase=Finished;
        return true;
    }
};
}
