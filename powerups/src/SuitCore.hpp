#pragma once
#include "IceCore.hpp"

// Frame clocks and speeds from the supplied Wii player's Propeller and
// Penguin tables. CTR still resolves movement against the actual course.
namespace outfit {
enum Form : unsigned { Plain, Ice, Penguin, Propeller };
inline bool suit(Form f) {return f==Penguin || f==Propeller;}
inline bool cold(Form f) {return f==Ice || f==Penguin;}

enum Move : unsigned { Free, Spin, Twirl, Rise, Glide, Drill, Belly, Paddle, Land };
enum Key : unsigned { Jump=1,Run=2,Shake=4,Up=8,Down=16,Left=32,Right=64 };
enum Sound : unsigned { Quiet, SpinStart, AirTurn, Launch, Gust, Dive, DrillHit, Flap, BellyStart, Skip, Stroke, Kick };
struct Contact {
    bool floor,head,left,right,ice,wet,swim,blocked;
    float dx,dy;
    int facing;
    bool surface=false;
    bool wallSlide=false,wallJump=false;
};
inline float chase(float v,float goal,float step) {
    return v<goal ? ice::minf(v+step,goal) : ice::maxf(v-step,goal);
}
struct Moves {
    Form form;
    Move mode;
    unsigned held,pressed,age,turn,rotor;
    int dir,cooldown,remaining,rate,rotorRate,burst,tilt;
    float x,y,goal,walk,stroke,drift;
    bool spent,offGround,fromGround,onWater,leap,kick,heldJump,fast;
    bool setX,setY,skipping;
    unsigned sprint,coast;
    int volley;
    Sound event;

    bool flying() const {return mode==Rise || mode==Glide || mode==Drill;}
    bool spinning() const {return mode==Spin || mode==Twirl || flying();}
    bool freeShot() const {return form!=Propeller && !spinning() && mode!=Belly && mode!=Land;}
    bool sliding() const {return mode==Belly;}
    int horizontal() const {return int(!!(held&Right))-int(!!(held&Left));}
    int vertical() const {return int(!!(held&Up))-int(!!(held&Down));}
    void change(Move m) {
        age=0;mode=m;turn=0;rate=0;burst=0;volley=0;sprint=coast=0;
        remaining=0;onWater=false;leap=false;fast=false;tilt=0;heldJump=false;skipping=false;
    }
    void reset(Form f) {*this={};form=f;}
    void controls(const Contact& c,unsigned& keys,unsigned& edge) {
        held=keys;pressed=edge;event=Quiet;volley=0;
        bool shake=edge&Shake;
        int h=horizontal();
        if(c.blocked) {
            change(Free);return;
        }
        // L and R take the place of shaking the Wii Remote.
        keys&=~Shake;edge&=~Shake;
        if(c.floor || c.swim)spent=false;
        if(mode==Belly && c.wet && c.surface && ice::absval(x)>1.4f && c.dy<=0)onWater=true;
        const bool underwater=c.swim && !onWater && !(mode==Belly && skipping);
        if(form==Penguin && underwater) {
            if(mode!=Paddle) {
                change(Paddle);x=c.dx;y=c.floor?0:ice::clamp(c.dy,-.9f,.9f);stroke=0;drift=.3f;dir=c.facing;
            }
            if((edge&Jump) && !c.surface) {
                burst=37;event=Stroke;
                keys&=~Jump;edge&=~Jump;
            }
            if(!c.surface)keys&=~Jump;
            return;
        }
        if(underwater){change(Free);return;}
        if(mode==Paddle)change(Free);
        if(mode==Land && ((keys&(Left|Right)) || (edge&Jump)))change(Free);
        // Three forward running samples near the top of Gold's dash are
        // enough for a belly slide. A wall, a landing with Jump held, or
        // a shove without a matching direction cannot trigger it.
        bool straight=form==Penguin && mode==Free && c.floor && !c.wet &&
                      (held&Run) && h && h*c.dx>=2.65f && !(held&(Jump|Up|Shake)) &&
                      !(h<0?c.left:c.right);
        sprint=straight?sprint+1:0;
        if(form==Penguin && mode==Free && c.floor && ((held&Down) || sprint>=3) &&
           ice::absval(c.dx)>=1.25f && !(pressed&(Jump|Shake)) && h*c.dx>=0) {
            change(Belly);event=BellyStart;
            x=c.dx;dir=x<0?-1:1;
            float gain=ice::clamp(ice::absval(x)*.32f+.12f,.42f,.92f);
            goal=dir*ice::minf(4.f,ice::absval(x)+gain);
        }
        if(mode==Belly) {
            if((c.floor || onWater) && (pressed&Jump)) {
                if((held&Down) || h==dir) {
                    // Leave Jump in the native key stream. On land the
                    // game already scales the launch with running speed
                    // and cuts the ascent when Jump is released.
                    skipping=onWater && !c.floor;
                    leap=true;onWater=false;event=Skip;
                    if(skipping) {
                        y=ice::clamp(3.f+(ice::absval(x)-1.5f)*.6f,3.f,3.627f);
                        remaining=20;
                    }
                } else change(Free);
            }
            if(mode==Belly) {
                if((c.floor || onWater) && !leap)keys|=Down;
                else {keys&=~Down;edge&=~Down;}
                if(h==-dir) {keys&=~(Left|Right);edge&=~(Left|Right);}
                return;
            }
        }
        // Gold can change WallSlide to WallJump during this very input
        // tick. Keep the normal jump edge for the native wall controller.
        if(form==Propeller && !c.floor && (pressed&Jump)) {
            const bool intoWall=(h<0 && c.left) || (h>0 && c.right);
            if(c.wallJump || c.wallSlide || intoWall)return;
            shake=true;
        }
        if(mode==Rise || mode==Glide) {
            if((pressed&Down) && age>=1) {
                change(Drill);event=Dive;rate=4096;x=0;y=0;
            } else if(shake && mode==Glide) {
                rate=5000;event=Gust;fast=true;
            }
        } else if(shake && !cooldown && mode==Free && !c.wet && !c.head && !(held&Down)) {
            dir=c.facing;x=c.dx;y=c.dy;offGround=!c.floor;fromGround=c.floor;
            if(form==Propeller && !spent) {
                change(Rise);remaining=fromGround?38:50;spent=true;rate=12000;
                if(fromGround)y=.5f;
                event=Launch;
            } else if(c.floor) {
                change(Spin);event=SpinStart;rate=8192;cooldown=30;
            } else {
                change(Twirl);event=AirTurn;rate=5120;cooldown=30;
            }
            if(fromGround) {keys|=Jump;edge|=Jump;}
        }
        if(mode==Spin || mode==Rise || mode==Glide) {
            if(mode==Spin || mode==Rise)keys|=Jump;
            keys&=~Down;edge&=~Down;
        }
        if(mode==Drill) {
            keys&=~(Jump|Left|Right);
            edge&=~(Jump|Left|Right);
            if(!age){keys|=Down;edge|=Down;}
        }
    }

    void update(const Contact& c) {
        using namespace ice;
        setX=setY=false;volley=0;kick=false;
        if(cooldown)--cooldown;
        if(c.blocked) {change(Free);return;}
        if(!c.floor)offGround=true;
        if(c.floor && mode!=Rise)spent=false;
        int h=horizontal(),v=vertical();
        if(form==Propeller) {
            // Observe the accepted kick after Gold's update as well. Its
            // slide bit is already clear at this point. Do not overwrite
            // either component of the kick, or play a launch on top of it.
            if(c.wallJump) {
                if(event==Launch)spent=false;
                change(Free);event=Quiet;cooldown=0;
            }
            int r=mode==Rise?16128:mode==Drill?12544:mode==Glide?8192:
                  !c.floor?4050:600+int(980*absval(c.dx));
            rotorRate=int(chase(float(rotorRate),float(r),mode==Rise?1600:430));
            rotor=(rotor+rotorRate)&65535;
        }
        walk+=absval(c.dx)*1.65f;
        if(walk>=60.f)walk-=60.f;
        if(c.swim && mode!=Paddle && mode!=Belly)change(Free);
        if(spinning() && c.floor && (offGround || age>3)) {
            bool dive=mode==Drill;
            change(dive?Land:Free);
            if(dive)event=DrillHit;
            spent=false;
        }
        ++age;
        if(mode==Spin) {
            if(age==1)setY=true,y=3.227f;
            if(age==9 || age==15)volley=age==9?dir:-dir;
            if(c.head || age>=30)rate=0;
            turn=(turn+rate)&65535;
            if(!rate)change(Free);
        } else if(mode==Twirl) {
            turn=(turn+rate)&65535;
            if(age<=6 && c.dy<-.35f && !c.head){setY=true;y=-.35f;}
            if(age==13)change(Free);
        } else if(mode==Rise || mode==Glide) {
            setX=setY=true;
            turn=(turn+rate)&65535;
            if(mode==Rise) {
                rate=rate>3200?rate-200:3000;
                y=chase(y,fromGround?3.f:2.5f,fromGround?.7f:1.f);
                if(c.head) {y=-1.5f;remaining=1;}
                if(--remaining<=0) {mode=Glide;age=0;rate=3000;}
            } else {
                rate=rate>1080?rate-80:1000;
                fast=rate>=2000;
                y=maxf(y-.1f,fast?-1.f:-1.25f);
                if(c.head && y>0)y=-.5f;
                if(rate==1000 && (age%21==8 || age%21==19))event=Flap;
            }
            float speed=mode==Rise?2.5f:1.5f;
            // The camera frame is not collision geometry. Only a physical
            // head contact, drill input or the normal flight clock ends lift.
            if(h)x=chase(x,h*speed,mode==Rise?.08f:h*x<0?.11f:.07f);
            else x=chase(x,clamp(x,-speed,speed),.05f);
            if((c.left && x<0) || (c.right && x>0))x=0;
        } else if(mode==Drill) {
            setX=setY=true;turn=(turn+rate)&65535;
            if(rate<11900)rate+=280;
            y=maxf(-6.f,y-.45f);x=0;
        } else if(mode==Land) {
            if(age>=12)change(Free);
        } else if(mode==Belly) {
            leap=false;
            // A skim over liquid can lack a native takeoff. Assist only
            // that case, up to the duration of a normal held ascent.
            // Once released, pressing Jump in the air cannot re-arm it.
            if(skipping) {
                const bool launch=event==Skip;
                if(c.head || c.floor || !(held&Jump) || !remaining ||
                   (launch ? c.dy>0 : c.dy<=0))skipping=false;
                else {
                    if(!launch)y-=.06f;
                    --remaining;
                    setY=true;
                }
            }
            if(c.surface && c.wet && !setY && c.dy<=0 && absval(x)>1.4f)onWater=true;
            if(!c.surface || setY || absval(x)<=1.4f)onWater=false;
            heldJump=!c.floor && !onWater;
            if(!heldJump || (drift>=0 && c.dy<0))burst=0;
            else ++burst;
            drift=c.dy;
            const bool grounded=c.floor || onWater;
            const bool driving=h==dir && (held&Run);
            const bool rolling=!(held&Down) && h==0;
            if(!rolling)coast=0;
            else if(grounded)++coast;
            bool stop=(dir<0?c.left:c.right) || h==-dir || (coast>=16 && grounded);
            if(stop || (absval(x)<.6f && age>8))change(Free);
            else {
                setX=true;
                if(rolling && grounded) {
                    x=chase(x,0,c.ice?.036f:onWater?.054f:.095f);
                    goal=x;
                } else if(absval(x)<absval(goal))x=chase(x,goal,.085f);
                else if(grounded) {
                    if(driving)x=chase(x,3.65f*dir,.022f);
                    else x=chase(x,0,c.ice?.005f:onWater?.01f:.014f);
                    goal=x;
                }
            }
        } else if(mode==Paddle) {
            if(!c.swim) {change(Free);return;}
            bool power=burst>0;
            if(burst) --burst;
            setX=setY=true;
            if(h)dir=h;
            float axis=h && v?.70710678f:1.f;
            float sx=h*(power?2.4f:1.5f)*axis;
            float sy=v*(power?2.f:1.2f)*axis;
            if(!h && !v && power)sx=dir*2.4f;
            x=chase(x,sx,power?.2f:h?.05f:.03f);
            y=chase(y,sy,power?.2f:v?.05f:.03f);
            if((c.left && x<0) || (c.right && x>0))x=0;
            if((c.head || c.surface) && y>0)y=0;
            if(c.floor && y<0)y=0;
            if(c.surface && (pressed&Jump)){setY=false;y=c.dy;}
            int aim=v*(h?8192:15872);
            tilt=int(chase(float(tilt),float(aim),768.f));
            drift=chase(drift,(v || h)?1.f:.3f,.06f);
            float old=stroke;
            stroke+=drift;
            if(stroke>=18)stroke-=18;
            kick=!power && ((old<1 && stroke>=1) || (old<9 && stroke>=9));
            if(kick)event=Kick;
        }
    }
};
}
