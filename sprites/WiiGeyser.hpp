#pragma once
// Wii USA r2 d_basesNP. daIntermittent's scale integrator starts at
// 0x95730, with state timers at 0x9584c, 0x95944 and 0x95da4.
// The collision surface follows ef_sandpillar, six pixels below its tip.
namespace wii_geyser {
constexpr unsigned tag=0x53d00000u;
constexpr float peak=.95f, riseRate=.017f;
enum class Stage : unsigned char { Sign, Rise, Surge, Fade, Rest };

struct Pulse {
    Stage stage;
    int age;
    float scale,step,target;
    void change(Stage next) {stage=next;age=0;}
    void approach(float speed) {
        if(step<target)step=step+speed<target?step+speed:target;
        else if(step>target)step=step-speed>target?step-speed:target;
        scale+=step;
    }
    void advance() {
        ++age;
        switch(stage) {
            case Stage::Rest:
                if(age>=90)change(Stage::Sign);
                return;
            case Stage::Sign:
                if(age>=60) {
                    scale=0;step=target=riseRate;
                    change(Stage::Rise);
                }
                return;
            case Stage::Rise:
                approach(.0008f);
                if(scale>=peak) {
                    scale=peak;target=0;
                    change(Stage::Surge);
                } else if(scale>=peak*.8f)target=riseRate*.25f;
                return;
            case Stage::Surge: {
                const float previous=step,prior=scale;
                approach(.00015f);
                if(step==0 && previous!=0) {
                    target=previous>0?-riseRate:riseRate;
                    if(previous>0 && age>120)change(Stage::Fade);
                }
                if((prior<peak && scale>=peak) || (prior>peak && scale<=peak))
                    target=0;
                return;
            }
            case Stage::Fade:
                if(age>=100) {
                    scale=step=target=0;
                    change(Stage::Rest);
                }
        }
    }
    float height()const {
        if(stage==Stage::Fade && age>80)return scale*(100-age)*.05f;
        return scale;
    }
    bool solid()const {
        return scale>.038f && (stage!=Stage::Fade || age<80);
    }
    bool pushing()const {
        return stage==Stage::Rise || stage==Stage::Surge || (stage==Stage::Fade && age<60);
    }
};

inline bool relevant(unsigned key) {
    return key==0x201 || key==0x205 || key==0x414;
}
}
