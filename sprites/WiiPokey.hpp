#pragma once
// Source references throughout are file positions in the supplied USA r2
// d_enemiesNP.rel and virtual addresses in unmodified Gold USA.
namespace wii_pokey {
constexpr unsigned tag=0x504b0000u;
constexpr unsigned room=0x0205;
inline bool marked(unsigned value,unsigned key) {
    return (value&0xfffffff8u)==tag && key==room;
}
// daEnSanbo::onCreate, f9ffc to fa038. The Gold speed LUT at 576280
// exactly matches the Wii values at 1315e0, including the two-piece entry.
inline unsigned size(unsigned data) {return (data&7)+2;}
inline float speed(unsigned n) {
    return n<=1?0:n>=9?.03125f:(9-n)*.0625f;
}
// fbdc4: a BGM cue latches the room timer for 100 frames. SanboEl
// swaps material and geometry at 60% of the 24-frame growth pulse (fcdd0).
struct Beat {
    unsigned char left,age;
    bool fruit,transition,held;
    bool advance(bool cue) {
        bool trigger=cue && !held;
        held=cue;
        bool changed=false;
        if(left) {
            if(!--left){age=0;transition=true;changed=true;}
        } else if(trigger) {
            left=100;age=0;transition=true;changed=true;
        }
        if(transition) {
            ++age;
            if(age==14)fruit=left!=0;
            if(age==24)transition=false;
        }
        return changed;
    }
    float scale()const {
        if(!transition)return 1;
        return 1.f+.3f*(age<14?age*(1.f/14):(24-age)*.1f);
    }
};
struct Meal {
    static constexpr int token=-2048;
    unsigned pieces;
    bool fruit,head;
    bool alive(int id)const {return id==token && pieces;}
};
} // namespace wii_pokey
