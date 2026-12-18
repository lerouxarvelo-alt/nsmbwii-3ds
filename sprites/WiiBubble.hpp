#pragma once

namespace wii_bubbles {
constexpr unsigned waterKey=0x0702;
constexpr unsigned platformTag=0x57540000;
constexpr unsigned coinTag=0x57430000;

struct Ball {
    short x, y;
    unsigned char shape, distance;
    bool horizontal, reverse;
    float width()const {return shape==0 ? 128.f : shape==1 ? 80.f : 160.f;}
    float height()const {return shape==0 ? 128.f : shape==1 ? 160.f : 80.f;}
};
struct Binding {
    short x, y;
    unsigned char owner;
};

struct Motion {
    float shift;
    bool reverse;
    void start(const Ball& ball) {
        shift=0;
        reverse=ball.reverse;
    }
    void advance(const Ball& ball) {
        // REL d_basesNP, 0x152a90. Travel eases near each endpoint,
        // reaching the exact extrema even for a one-tile bob.
        const float limit=ball.distance*16.f;
        float speed=(limit-(shift>0?shift:-shift))*.0625f+.125f;
        if(speed>.5f)speed=.5f;
        shift+=reverse?-speed:speed;
        if(shift>=limit) {shift=limit;reverse=true;}
        else if(shift<=-limit) {shift=-limit;reverse=false;}
    }
    float dx(const Ball& ball)const {return ball.horizontal?shift:0;}
    float dy(const Ball& ball)const {return ball.horizontal?0:shift;}
};

struct Region {
    float x, y, rx, ry;
    void place(const Ball& ball,const Motion& motion) {
        x=ball.x+motion.dx(ball);
        y=-ball.y+motion.dy(ball);
        rx=ball.width()*.5f;
        ry=ball.height()*.5f;
    }
    // Match the Gold player contact band. Penguin controls use it to
    // distinguish a jump out of water from a directional swim stroke.
    bool nearSurface(float px,float py,float& level)const {
        if(!contains(px,py,&level) && !contains(px,py-5.f,&level))return false;
        return py>level-19.f && py<level+5.f;
    }
    bool contains(float px,float py,float* surface)const {
        const float dx=px-x, dy=py-y;
        if(dx < -rx || dx>rx || dy < -ry || dy>ry)return false;
        const float ux=dx/rx, uy=dy/ry;
        const float chord=1.f-ux*ux;
        if(uy*uy>chord)return false;
        if(surface) {
#ifdef __arm__
            float h;
            asm("vsqrt.f32 %0, %1":"=t"(h):"t"(chord));
#else
            const float h=__builtin_sqrtf(chord);
#endif
            *surface=y+ry*h;
        }
        return true;
    }
};
}
