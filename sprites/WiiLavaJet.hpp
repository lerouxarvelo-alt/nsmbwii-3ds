#pragma once

namespace wii_lava {
constexpr float projectionX=.79f,projectionY=.87f;

struct Jet {
    unsigned short key;
    unsigned char area,zone;
    unsigned short x,y,settings;
    bool matches(unsigned level,unsigned room,unsigned view) const {
        return level==key && area==room && zone==view;
    }
    unsigned pulses(unsigned shift) const {
        const unsigned n=(settings>>shift)&7;
        return n?n:3;
    }
    float peak() const {
        constexpr float heights[]={1.35f,1.215f,1.08f,.945f,.81f,.675f,.0675f,.675f};
        return heights[(settings>>12)&7];
    }
};

enum class Phase:unsigned char {Off,Idle,Wake,Warn,Rise,Peak,Fall};

struct Motion {
    float scale,rate,aim;
    unsigned short count;
    Phase phase;
    bool slowing;

    void rise() {
        phase=Phase::Rise;
        rate=.4f*.017f;
        aim=.017f;
        slowing=false;
    }

    void start(const Jet& jet) {
        *this={};
        if(jet.settings&1) {
            scale=.1631f;
            rise();
        } else {
            phase=Phase::Idle;
            count=60;
        }
    }

    void accelerate(float acceleration) {
        if(rate<aim-acceleration)rate+=acceleration;
        else if(rate>aim+acceleration)rate-=acceleration;
        else rate=aim;
    }

    // Both low bubbling and the full eruption reverse their velocity
    // at a crest/trough. Start braking on crossing the center scale.
    bool pulse(float center,float speed,float accel,bool high) {
        const float before=scale,oldRate=rate;
        accelerate(accel);
        scale+=rate;
        if(rate==0 && oldRate!=0) {
            if((oldRate>0)==high && --count==0)return true;
            aim=oldRate>0?-speed:speed;
        }
        if((before<center && scale>=center) || (before>center && scale<=center))
            aim=0;
        return false;
    }

    // Scale and easing follow the original d_basesNP firepillar states
    // 0x1a2500..0x1a2fc4. No runtime PowerPC code or assets are embedded.
    void advance(const Jet& jet) {
        switch(phase) {
        case Phase::Off:
            start(jet);
            break;
        case Phase::Idle:
            if(--count==0) {
                phase=Phase::Wake;
                rate=.0075f;
            }
            break;
        case Phase::Wake:
            scale+=rate;
            if(scale>=.18f) {
                phase=Phase::Warn;
                scale=.18f;
                aim=0;
                count=jet.pulses(8);
            }
            break;
        case Phase::Warn:
            if(pulse(.18f,.0075f,.0002f,false))rise();
            break;
        case Phase::Rise:
            accelerate(.0003f);
            scale+=rate;
            if(!slowing && scale>=jet.peak()-.28f) {
                aim=.6f*.017f;
                slowing=true;
            } else if(slowing && scale>=jet.peak()) {
                scale=jet.peak();
                aim=0;
                phase=Phase::Peak;
                count=jet.pulses(4);
            }
            break;
        case Phase::Peak:
            if(pulse(jet.peak(),.6f*.017f,.0003f,true)) {
                phase=Phase::Fall;
                rate=0;
                aim=-.08f;
            }
            break;
        case Phase::Fall:
            accelerate(.0006f);
            scale+=rate;
            if(scale<=0.f) {
                phase=Phase::Idle;
                scale=rate=aim=0;
                count=150;
            }
            break;
        }
    }

    bool contact(float dx,float feet,float modelHeight) const {
        // Source collision radius 18, half-width of player sensor 5.
        constexpr float extent=18.f*projectionX+5.f;
        return dx>-extent && dx<extent && feet>=0 && feet<modelHeight*scale*projectionY*.9f;
    }
};

static bool relevant(unsigned key) {
    return key==0x0801 || key==0x0805 || key==0x0807 || key==0x0906;
}
}
