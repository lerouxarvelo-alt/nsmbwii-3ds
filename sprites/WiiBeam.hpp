#pragma once

// Wii t51. The original controller and linkage both use 65536 units/turn.
// Increasing roll lowers the right end. The model rotation is its negative.
namespace wii_beam {
constexpr int step=1536, speed=560, limit=6700, dead=910;
constexpr float halfSpan=116.f, top=8.f;

struct Sample {
    int x,y,z;
    bool valid() const {
        if(x<-480 || x>480 || y<-640 || y>640 || z<-640 || z>640)return false;
        const int magnitude=x*x+y*y+z*z;
        return magnitude>=400*400 && magnitude<=628*628;
    }
};

// Gold already samples the accelerometer at 512 units per gravity.
// Establish a fresh reference each time a player lands. Gravity supplies an
// absolute angle, so a noisy sample cannot integrate into a permanent drift.
struct Gravity {
    int sum,reference,filtered,last;
    unsigned frames,bad;
    static int angle(int x) {
        float s=float(x)*(1.f/512.f);
        const float q=s*s;
        // asin(x) in turn units, sufficient even near the fourth notch.
        return int(10430.37835f*s*(1.f+q*(1.f/6.f+q*(3.f/40.f+
                    q*(5.f/112.f+q*(35.f/1152.f+q*(63.f/2816.f)))))));
    }
    int read(Sample sample) {
        constexpr unsigned window=8;
        if(!sample.valid()) {
            if(frames<window)frames=0;
            if(++bad>3){*this={};return 0;}
            return last;
        }
        bad=0;
        const int x=sample.x;
        if(frames<window) {
            // Wait for the hand to settle after boarding or a shake.
            if(!frames || x*int(frames)-sum>28*int(frames) ||
               sum-x*int(frames)>28*int(frames)) {
                sum=x;
                frames=1;
            } else {
                sum+=x;
                if(++frames==window) {
                    filtered=sum/int(window);
                    reference=angle(filtered);
                }
            }
            return 0;
        }
        filtered+=(x-filtered)/3;
        const int delta=angle(filtered)-reference;
        const int signedRoll=delta>dead?delta-dead:delta<-dead?delta+dead:0;
        last=signedRoll>limit?limit:signedRoll<-limit?-limit:signedRoll;
        return last;
    }
};

struct Linkage {
    int roll,target;
    unsigned wait;
    bool move(int demand) {
        if(wait && --wait)return false;
        if(roll==target) {
            const int wanted=demand/step;
            if(wanted==roll/step)return false;
            target+=wanted>roll/step?step:-step;
        }
        if(roll+speed<target)roll+=speed;
        else if(roll-speed>target)roll-=speed;
        else {
            roll=target;
            wait=3;
            return true;
        }
        return false;
    }
};

enum Cue : unsigned { boarded=1, released=2, clicked=4 };

struct Controller {
    Gravity gravity;
    Linkage motor;
    unsigned color,frame,palette;
    unsigned tick(unsigned rider,bool up,bool down,Sample sample) {
        unsigned signals=0;
        if(color!=rider) {
            gravity={};
            color=rider;
            if(rider)palette=rider;
            signals=rider?boarded:released;
        }
        if(rider) {
            if(frame<10)++frame;
        } else {
            if(frame)--frame;
            if(!frame)palette=0;
        }
        int demand=0;
        if(color) {
            demand=gravity.read(sample);
            if(up || down)demand=up==down?0:up?-limit:limit;
        }
        if(motor.move(demand))signals|=clicked;
        return signals;
    }
};

// Keep the gear coupled to the beam. The badge cancels the whole-degree
// part of the rotation while the cog turns a further five times as far.
struct Rotation {
    float c,s;
    static Rotation radians(float a) {
        // Reduce within a quarter turn to keep the error under 1e-5.
        constexpr float pi=3.14159265358979323846f;
        bool flip=false;
        if(a>pi*.5f){a-=pi;flip=true;}
        else if(a<-pi*.5f){a+=pi;flip=true;}
        const float t=a*a;
        float co=1.f-t*(.5f-t*(1.f/24-t*(1.f/720-t*(1.f/40320-t/3628800))));
        float si=a*(1.f-t*(1.f/6-t*(1.f/120-t*(1.f/5040-t*(1.f/362880-t/39916800)))));
        return flip?Rotation{-co,-si}:Rotation{co,si};
    }
    static Rotation joint(int roll,unsigned bone) {
        const float z=-roll*(3.14159265358979323846f/32768.f);
        const float compensation=int(roll*90/16384)*(3.14159265358979323846f/180.f);
        return radians(bone==1 ? z+compensation:bone==2 ? z-5.f*compensation:z);
    }
};
} // namespace wii_beam
