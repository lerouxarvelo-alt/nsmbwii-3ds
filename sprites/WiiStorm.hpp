#pragma once

// 2-4. The Wii TAG_WIND controller lives in d_basesNP at 0x13f340.
// It begins in the gust phase, then cycles through calm and warning.
// All times are in game updates. Fade toward the target with the same
// bounded approach as the Wii executable at 0x8015f140.
namespace wii_storm {
enum Phase : unsigned char { Warning, Gust, Calm };

struct Weather {
    Phase phase;
    unsigned age;
    float level;
    unsigned ticks;
    float travel;

    void reset() {
        phase=Gust;
        age=ticks=0;
        level=1;
        travel=0;
    }
    static float approach(float v,float target,float rate,float high,float low) {
        float delta=target-v;
        if(delta==0)return v;
        float amount=(delta>0?delta:-delta)*rate;
        if(amount>high)amount=high;
        if(amount<low)amount=low;
        if(delta>0)return delta<=amount?target:v+amount;
        return -delta<=amount?target:v-amount;
    }
    float advance(unsigned flags) {
        const float speeds[]={.1f,.4f,.6f,1.f};
        const float max=speeds[flags&3];
        const int sign=(flags&(1u<<20))?-1:1;
        const unsigned on=(flags>>28)*60,off=((flags>>24)&15)*60;
        if(on && off) {
            const Phase active=phase;
            const unsigned limit=phase==Warning?180:phase==Gust?on:off;
            if(age++>limit) {
                phase=phase==Warning?Gust:phase==Gust?Calm:Warning;
                age=0;
            }
            if(active==Warning)level=approach(level,.1f/max,.5f,.1f,.01f);
            else level=approach(level,active==Gust?1:0,.025f,.01f,.001f);
        }
        ++ticks;
        travel+=.8f+level*5.4f;
        if(travel>=3360)travel-=3360;
        return max*level*sign;
    }
};

// The character filters weak gusts twice before applying force. The
// stage still shows particles and plays the warning sound below this
// threshold. See the Wii player at 0x8004c700 and 0x8004c780.
struct Drift {
    bool wasAirborne;
    int grace;
    float velocity;

    static float force(float wind) {
        float filtered=wind<0?-wind:wind;
        for(int i=0;i<2;i++)filtered=filtered<.1f?0:(filtered-.1f)/.9f;
        return filtered*(wind<0?-1.11111f:1.11111f);
    }
    void advance(float wind,bool floor,bool duck,bool left,bool right,float& speed) {
        const float strength=force(wind);
        float limit=(strength>0?strength:-strength)*3.f;
        float accel=strength*.5f;
        if((velocity>0 && right) || (velocity<0 && left))velocity=0;
        if(floor) {
            if(wasAirborne) {
                speed+=velocity;
                velocity=0;
                wasAirborne=false;
            }
            grace=3;
            limit*=duck?.45f:.55f;
            velocity+=accel;
        } else {
            wasAirborne=true;
            if(grace)--grace;
            else if(speed*velocity<0)speed+=accel;
            else velocity+=accel;
        }
        if(velocity>limit)velocity=limit;
        if(velocity< -limit)velocity= -limit;
        if((velocity>0 && right) || (velocity<0 && left))velocity=0;
    }
};

inline bool relevant(unsigned key,unsigned area,float x) {
    // Only the main span of the first area has a wind controller.
    return key==0x0204 && area==0 && x>=304 && x<7472;
}
} // namespace wii_storm
