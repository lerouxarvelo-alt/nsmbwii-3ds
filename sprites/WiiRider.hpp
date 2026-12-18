#pragma once
#include "WiiRiderPose.hpp"

// Gameplay simulation shared by native and host tests. World owns actor
// lifetimes. State stores actor IDs, never dereferences an old actor.
namespace riding {
enum class Phase : unsigned char {Absent,Egg,Hatching,Loose,Mounted,RunAway};
enum class Mouth : unsigned char {Idle,Reach,Retract,Take,Loaded,Spit};
enum class Cue : unsigned char {Pop,Hatch,Board,Off,Flutter,Lick,Miss,Gulp,Spit,Hit,Catch,Wall,GroundOff,Count};
enum class Food : unsigned char {None,Swallow,Hold,Fruit};

struct Input {
    float x,y,dx,dy;
    int face;
    bool floor,roof,jump,duck,lick,off,blocked,water,mega,damage;
    int hip;
};
struct Output {
    bool snap,off,boost;
    float x,y,dy;
};
static bool eligible(unsigned key) {
    for(const auto& p:spawns)if(p.key==key)return true;
    return false;
}
static bool block(unsigned key,unsigned area,float x,float y) {
    for(const auto& p:spawns)if(p.key==key && p.area==area &&
         x==16*p.x+8 && y==-16*(p.y+1))return true;
    return false;
}

// The spit leaves the mouth on frame 8 of the source clip. The native
// shell then uses its own floor, wall and enemy collision handlers.
struct ShellLaunch {
    float x,y,vx;
    int dir;
    static constexpr float vy=1.4f, gravity=-.09375f;
    static constexpr unsigned grace=16;
};

struct Rider {
    Phase state;
    Mouth mouth;
    float x,y,vx,vy,step,tip,ageMouth,flightX,flightY;
    int dir,flightDir;
    unsigned age,cycle,feet,air,flutter,cooldown,flightLife;
    float lift,phaseLift,lastDy;
    bool canFlutter,low,hold,cargo,visible,fruit;
    ice::Target captured;
    float offsetX,offsetY;
    Animation pose;

    bool mounted()const{return state==Phase::Mounted;}
    bool active()const{return state!=Phase::Absent;}
    void hatch(float px,float py,int face) {
        *this={};
        state=Phase::Egg;x=px;y=py;dir=face;
        pose.egg=1;
    }
    void board(float px,float py,int face) {
        state=Phase::Mounted;age=feet=air=flutter=cooldown=0;
        x=px;y=py;dir=face;vx=vy=0;canFlutter=true;step=0;
        lift=phaseLift=lastDy=0;
        pose={ride_on,0,0,0,mouth==Mouth::Loaded};
    }
    void animate(Track track,float phase) {
        unsigned blink=cycle%161;
        pose={track,phase,0,blink<2?1u:blink<6?2u:blink<8?1u:0u,
              mouth==Mouth::Loaded || (mouth==Mouth::Take && cargo && ageMouth>=(hold?9:10))};
    }

    template<class World>
    void drop(World& world,bool reward) {
        if(cargo)world.remove(captured,reward);
        cargo=visible=hold=false;
        flightLife=0;
    }
    template<class World>
    void dismiss(World& world) {
        drop(world,false);
        *this={};
    }
    template<class World>
    void off(World& world,const Input& in,Output& out,bool hit) {
        // An unmounted Yoshi keeps an already captured shell. The
        // player can climb back on and spit the same actor later.
        const bool keep=cargo && hold && !flightLife;
        if(keep)visible=false;
        else if(!flightLife)drop(world,false);
        state=hit?Phase::RunAway:Phase::Loose;
        age=0;cooldown=19;flutter=0;mouth=keep?Mouth::Loaded:Mouth::Idle;
        x=in.x;y=in.y;
        vx=hit?-in.face*1.85f:0.f;
        dir=hit?-in.face:in.face;
        vy=hit?1.2f:0.f;
        // Wii initializeState_RideOffJump uses 2.85 on the ground.
        // setRideOffYoshiJump uses base jump speed + 0.1 while airborne.
        out.off=true;
        out.dy=hit?3.3f:in.floor?2.85f:3.728f;
        animate(hit?Rrun:Rwait,0);
        world.play(hit?Cue::Hit:in.floor?Cue::GroundOff:Cue::Off,x,y);
    }
    template<class World>
    void loose(World& world,const Input& in,Output& out) {
        if(cooldown)--cooldown;
        if(state==Phase::RunAway) {
            if(world.wall(x+vx+dir*7,y+7)||world.wall(x+vx+dir*7,y+17)) {
                dir=-dir;vx=-vx;
            }
            if(age>=240){state=Phase::Loose;vx=0;age=0;}
        }
        x+=vx;
        vy=ice::maxf(-4.f,vy-.19f);
        const float bottom=y+vy;
        if(vy<=0 && world.floor(x,bottom,y))vy=0;
        else y=bottom;
        if(world.lost(x,y,in.y)) {dismiss(world);return;}
        if(state==Phase::Hatching) {
            if(age<29)animate(set,age*1.92f);
            else if(age<47)animate(set_to_wait,(age-29)*1.75f);
            else {state=Phase::Loose;age=0;animate(Rwait,0);}
        } else if(state==Phase::RunAway)animate(Rrun,(age*3)%60);
        else animate(Rwait,(age*6%700)*.2f);

        float foot=in.y-y;
        if(!cooldown && (state!=Phase::Hatching || age>=12) && !in.blocked && !in.water && !in.mega &&
           ice::absval(in.x-x)<14.f && in.dy<=.4f && foot>=3.f && foot<=23.f &&
           !world.wall(x,y+8) && !world.wall(x,y+23)) {
            out.snap=true;out.x=x;out.y=y;
            board(x,y,in.face);
            world.play(Cue::Board,x,y);
        }
    }

    template<class World>
    void projectile(World& world) {
        if(!flightLife)return;
        flightX+=flightDir*4.8f;
        offsetX=flightX-captured.body.x;
        offsetY=flightY-captured.body.y-captured.body.h*.5f;
        if(world.wall(flightX+flightDir*6,flightY) ||
           world.strike({flightX,flightY-6,9,12},captured.id) || !--flightLife)
            drop(world,false);
    }

    static float reach(Track track,float time) {
        const Keyframe m(track,time);
        return .94f*m.position(22,2)+.342f*m.position(22,0);
    }
    Track returnClip(bool caught)const {
        if(!caught)return low?RSeat_fail:Reat_fail;
        if(hold)return low?RSeat_success:Reat_success;
        return low?RSeat_successB:Reat_successB;
    }
    void retract(bool caught,float depth) {
        mouth=caught?Mouth::Take:Mouth::Retract;
        const Track track=returnClip(caught);
        ageMouth=0;
        const float last=caught?9.f:curves[track].duration-1.f;
        while(ageMouth<last && reach(track,ageMouth)>depth+2)ageMouth+=.5f;
    }
    template<class World>
    void tongue(World& world,const Input& in) {
        if(in.lick && !in.blocked && !flightLife &&
           (mouth==Mouth::Idle || mouth==Mouth::Loaded)) {
            low=in.duck;dir=in.face;
            tip=9;ageMouth=0;
            mouth=mouth==Mouth::Loaded?Mouth::Spit:Mouth::Reach;
            world.play(mouth==Mouth::Spit?Cue::Spit:Cue::Lick,x,y);
        }
        if(mouth==Mouth::Idle || mouth==Mouth::Loaded)return;
        if(mouth==Mouth::Reach) {
            Track extend=low?RSeat:Reat;
            ageMouth=ice::minf(20,ageMouth+3);
            Keyframe matrix(extend,ageMouth);
            float h=y+matrix.position(22,1);
            float end=reach(extend,ageMouth);
            // Sweep the whole path. Wii attacks advance by 3 frames at a time.
            for(float d=tip;d<end;) {
                d=ice::minf(end,d+3.f);
                float xx=x+dir*d;
                if(world.wall(xx,h)) {world.play(Cue::Wall,x,y);retract(false,d);break;}
                if(d<12)continue;
                auto food=world.take({xx,h-5,5,10},captured);
                if(food!=Food::None) {
                    cargo=visible=true;hold=food==Food::Hold;fruit=food==Food::Fruit;
                    world.play(Cue::Catch,x,y);
                    retract(true,d);
                    break;
                }
            }
            tip=end;
            if(mouth==Mouth::Reach && ageMouth>=20) {
                retract(false,end);
                world.play(Cue::Miss,x,y);
            }
            if(mouth==Mouth::Reach){animate(extend,ageMouth);return;}
        }
        if(mouth==Mouth::Spit) {
            ageMouth+=1.f;
            const Track clip=low?RSeat_out:Reat_out;
            animate(clip,ageMouth);
            if(cargo && ageMouth==8) {
                const float front=reach(clip,ageMouth);
                const float height=Keyframe(clip,ageMouth).position(22,1);
                flightX=x+dir*front;
                flightY=y+height;
                const float speed=dir*2.5f+(dir*in.dx>0.f?.35f*in.dx:0.f);
                ShellLaunch launch{flightX,y+ice::maxf(0.f,height-8.f),speed,dir};
                if(world.releaseShell(captured,launch)) {
                    cargo=visible=hold=false;
                } else {
                    flightDir=dir;flightLife=56;visible=true;
                    offsetX=flightX-captured.body.x;
                    offsetY=flightY-captured.body.y-captured.body.h*.5f;
                }
            }
            if(ageMouth>=curves[clip].duration)mouth=Mouth::Idle;
            return;
        }
        bool caught=mouth==Mouth::Take;
        Track clip=returnClip(caught);
        animate(clip,ageMouth);
        if(caught && visible && cargo) {
            const auto sample=Keyframe(clip,ageMouth);
            offsetX=x+dir*reach(clip,ageMouth)-captured.body.x;
            offsetY=y+sample.position(22,1)-captured.body.y-captured.body.h*.5f;
            if(ageMouth>=(hold?9:10)) {
                visible=false;
                if(hold)world.play(Cue::Gulp,x,y);
            }
        }
        // The Wii eat state hides food before swallowing it. A shell
        // stays loaded. Fruit keeps the cheek full for 17 extra frames.
        const unsigned swallow=fruit?44:27;
        if(caught && cargo && !hold && ageMouth>=swallow) {
            world.play(Cue::Gulp,x,y);
            drop(world,true);
        }
        const unsigned finish=caught && !hold?swallow:curves[clip].duration;
        if(ageMouth>=finish)
            mouth=caught && cargo && hold?Mouth::Loaded:Mouth::Idle;
        else ++ageMouth;
    }

    template<class World>
    void wingbeat(World& world,const Input& in,Output& out) {
        // daYoshi_c enters the kick after falling past -2. A grounded
        // launch or a new enemy bounce restores the single kick.
        if(in.floor || (in.dy>2.7f && lastDy<=0.f)) {
            flutter=0;
            canFlutter=true;
        }
        lastDy=in.dy;
        if(in.floor || in.roof || in.blocked || in.hip || !in.jump) {
            flutter=0;
            return;
        }
        if(!flutter) {
            if(!canFlutter || in.dy>=-2.f)return;
            canFlutter=false;
            flutter=1;
            phaseLift=0;
            return;
        }
        if(flutter==1) {
            lift=in.dy;
            world.play(Cue::Flutter,x,y);
        }
        if(lift>2.4f) {
            flutter=0;
            return;
        }
        ++flutter;
        // A fixed acceleration first arrests a deep fall, then carries
        // the rider through the slow upward part of the flutter.
        lift+=lift<=-1.f?.2f:.07f;
        phaseLift+=ice::maxf(0.f,lift)*.5f;
        out.boost=true;
        out.dy=lift;
    }

    template<class World>
    Output advance(World& world,const Input& in) {
        Output out{};
        if(!active())return out;
        ++age;++cycle;
        if(cargo && !world.alive(captured.id)) {
            cargo=visible=hold=false;flightLife=0;mouth=Mouth::Idle;
        }
        projectile(world);
        if(state==Phase::Egg) {
            pose.egg=age+1;
            if(age>=49) {
                state=Phase::Hatching;age=0;
                animate(set,0);world.play(Cue::Hatch,x,y);
            }
            return out;
        }
        if(!mounted()){loose(world,in,out);return out;}
        x=in.x;y=in.y;
        if(in.mega){dismiss(world);return out;}
        if(in.damage || (in.off && !in.blocked) || in.water) {
            off(world,in,out,in.damage);
            if(in.water)out.dy=0;
            return out;
        }
        if(mouth==Mouth::Idle || mouth==Mouth::Loaded)dir=in.face;
        if(in.floor){++feet;air=0;}
        else{++air;feet=0;}
        wingbeat(world,in,out);
        step+=ice::absval(in.dx)*1.27f;
        if(step>=60)step-=60;
        if(age<15)animate(ride_on,age);
        else if(in.hip)animate(in.hip==1?Rhipsr:in.hip==2?Rhipat:Rhiped,age%10);
        else if(out.boost)animate(RFjump,phaseLift);
        else if(in.duck)animate(Rstoop,age%90);
        else if(!in.floor)animate(in.dy>=0?Rjump:Rjump2,in.dy>=0?air*.5f:air*.03f);
        else if(feet<7)animate(Rjumped,feet*.8f);
        else if(ice::absval(in.dx)>.22f)animate(ice::absval(in.dx)>=2.9f?Rb_dash:Rrun,step);
        else animate(Rwait,(age*6%700)*.2f);
        tongue(world,in);
        return out;
    }
};
} // namespace riding
