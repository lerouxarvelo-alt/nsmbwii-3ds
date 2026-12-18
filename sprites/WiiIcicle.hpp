#pragma once

// Source offsets below are file positions in the supplied USA r2
// d_enemiesNP.rel. A child is recreated by the small icicle's parent
// after impact. The giant's parent deliberately does not recreate it.
namespace wii_icicle {
enum class Phase : unsigned char { Idle, Tremor, Falling, Gone, Growing, Landed, Loose };
struct Point {
    unsigned short x,y,level;
    unsigned char area,zone,mesh;
    unsigned data;

    bool fixed() const {return mesh<2;}
    bool giant() const {return mesh==4;}
    bool tilts() const {return giant() && (data&1);}
    bool rail() const {return giant() && (data&0xf0);}
    unsigned trigger() const {
        // 7e640, 12120, 12240. In the castle use the snake block's
        // tail and a distance encoded relative to eight tiles.
        return rail()?(((data>>8)&15)+8)*16:giant()?128:64;
    }
    unsigned length() const {return giant()?80:(mesh&1)?32:16;}
    unsigned sensor() const {return giant()?64:length();}
    bool matches(unsigned key,unsigned a,unsigned z) const {
        return key==level && a==area && z==zone;
    }
};
struct Motion {
    float offset,velocity;
    short turn,spin;
    unsigned short age;
    Phase phase;

    void set(Phase p) {phase=p;age=0;}
    float scale() const {return phase==Phase::Growing?age*(1.f/240):1.f;}
    float shake() const {
        return phase==Phase::Landed && age<16?(age&2?3.f:0.f):0.f;
    }
    unsigned pose(const Point& p) const {
        const unsigned start=(p.mesh-2)*55;
        if(phase==Phase::Tremor)return start+age;
        if(phase==Phase::Falling || phase==Phase::Loose)
            return start+32+age%(p.giant()?47:23);
        return start;
    }
    void impact(const Point& p) {
        velocity=0;
        if(p.giant())set(Phase::Landed);
        else {offset=0;set(Phase::Gone);}
    }
    void topple(const Point& p) {
        // 12370: the rock wobbles for 16 ticks. 12a2c: only the tilted
        // variant rocks over after the additional 8-tick delay.
        if(age<16) {
            constexpr short wobble[]={0,512,0,-512,-512,0,512,0};
            turn+=wobble[age&7];
            ++age;
            if(age==16)turn=0;
        } else if(p.tilts() && age<26) {
            if(age<24){++age;return;}
            spin+=age==24?2:24;
            turn-=spin;
            if(turn<=-5461) {
                turn=-5461;
                spin=-spin;
                ++age;
            }
        }
    }
    void advance(const Point& p,float delta) {
        if(p.fixed())return;
        switch(phase) {
        case Phase::Idle:
            if(delta<=p.trigger() && delta>=-float(p.trigger()))set(Phase::Tremor);
            break;
        case Phase::Tremor:
            if(++age==32)set(Phase::Falling);
            break;
        case Phase::Falling:
        case Phase::Loose:
            // 7edd0, 12830 and 12bc4.
            velocity+=phase==Phase::Falling?.15625f:.1f;
            if(velocity>4)velocity=4;
            offset+=velocity;
            if(phase==Phase::Loose && !(p.data>>16))
                turn+=p.tilts()?-256:256;
            if(++age==512)set(Phase::Gone);
            break;
        case Phase::Landed:
            topple(p);
            break;
        case Phase::Gone:
            if(!p.giant() && ++age==30)set(Phase::Growing);
            break;
        case Phase::Growing:
            if(++age==240)set(Phase::Idle);
            break;
        }
    }
    bool contact(const Point& p,float dx,float feet,float r,float h) const {
        // Feet are measured down from the current suspension point.
        // ActivePhysics at 12e200/12e224, 12d054/12d078 and 12aeb4.
        if(phase==Phase::Gone || phase==Phase::Loose)return false;
        if(p.giant())return phase==Phase::Falling && dx> -8-r && dx<8+r &&
                            feet>64 && feet-h<80;
        const float k=scale();
        return k>0 && dx> -6*k-r && dx<6*k+r && feet>0 && feet-h<p.length()*k;
    }
};
} // namespace wii_icicle
