#pragma once
#include "WiiCoin.hpp"

// The two mushroom pairs in 1-5 share settings except for the travel sign.
// Distances are pixels and one turn is 65536. Model and collision coordinates
// use positive Y upward, just like ActorBase.
namespace wii_bolts {
using wii_coins::Bolt;
inline unsigned group(const Bolt& b) {return b.settings>>28;}
inline int sign(const Bolt& b) {return b.settings & 0x01000000u ? -1 : 1;}
inline float center(const Bolt& b) {return b.x+56.f;}
inline float span(const Bolt& b) {
    unsigned tiles=(b.settings>>8)&255;
    return float(tiles?tiles:8)*16;
}
inline float speed(const Bolt& b) {
    // All four source actors use the first entry in 0x1cba60.
    const unsigned mode=(b.settings>>4)&15;
    return mode==1 ? .43f : mode==2 ? .86f : 1.3f;
}

// Logic of Wii daPlBase's bolt spin. The grip can be renewed by shaking
// during the final nine frames. Its angle never resets on a renewal.
struct Spin {
    unsigned left,turn,age;
    void cancel() {left=0;turn=0;age=0;}
    bool start(bool action) {
        if(!action || left>=10)return false;
        if(!left) {turn=0;age=0;}
        left=30;
        return true;
    }
    void tick() {
        if(!left)return;
        --left;++age;
        turn=(turn+8192)&65535;
    }
    static float centerStep(float x,float target) {
        if(x<target-1)return x+1;
        if(x>target+1)return x-1;
        return target;
    }
    bool volley() const {return left==21 || left==15;}
};

struct Motion {
    enum Phase : unsigned char { Rest, Turning, Brake, Returning };
    Phase phase;
    float distance;
    unsigned short angle;
    unsigned char pause;
    bool sounding;
    float delta(const Bolt& b) const {return sign(b)*distance;}
    float top(const Bolt& b) const {return -float(b.y)+8.f+delta(b);}

    // The paired platform follows the driver's spin, not the character's
    // position. A release coasts for one movement step, then the return
    // begins after a brake step. At the travel limit rotation pauses twice.
    void advance(const Bolt& b,bool spinning) {
        sounding=false;
        switch(phase) {
        case Rest:
            if(!spinning)return;
            phase=Turning;
            angle+=8192;
            break;
        case Turning:
            distance+=speed(b);
            if(distance>=span(b)) {
                distance=span(b);pause=2;phase=Brake;
                return;
            }
            sounding=true;
            if(spinning)angle+=8192;
            else phase=Brake;
            break;
        case Brake:
            phase=Returning;
            break;
        case Returning:
            distance-=.2f;
            if(distance<=0) {
                distance=0;phase=Rest;pause=0;
                return;
            }
            if(spinning) {
                if(!pause)angle+=8192;
                phase=Turning;
            } else {
                if(pause)--pause;
                if(!pause) {
                    angle-=819;
                    sounding=true;
                }
            }
            break;
        }
    }
};
} // namespace wii_bolts
