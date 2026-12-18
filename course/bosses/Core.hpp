#pragma once

// Positions use Gold pixels and a local y axis measured upward from the deck.
// The simulation has no game pointers and can run unchanged in host tests.
namespace exclusive {
enum class Fight : unsigned char {None, Mage, Fire, Duel, Bomb};
constexpr float floorDepth=480.f;
constexpr float leftWall=80.f,rightWall=368.f,mid=224.f;
constexpr unsigned slabCount=8;
constexpr Fight fromKey(unsigned level) {
    return level==0x816 ? Fight::Mage : level==0x426 ? Fight::Fire :
           level==0x626 ? Fight::Duel : level==0x826 ? Fight::Bomb : Fight::None;
}
struct Point {float x,y;};
struct Body {
    Point foot;
    float radius,height,vy;
    int dx,dy;
    bool jump,boost,groundPound,invincible;
};
enum class Hazard : unsigned char {None,Contact,Fire,Shock};
enum class Signal : unsigned char {
    Warp,Charge,Cast,Fire,Wall,Dash,Crash,Spawn,Burst,Bomb,Launch,Hit,Finish
};
struct Event {Point where;Signal signal;unsigned index;};
struct Output {
    bool move,seat,clear;
    float jump;
    Point foot;
    Hazard damage;
    unsigned count;
    Event events[10];
    void send(Point p,Signal s,unsigned id=0) {
        if(count<10)events[count++]={p,s,id};
    }
};
inline float mag(float f){return f<0?-f:f;}
inline float limit(float x,float lo,float hi){return x<lo?lo:x>hi?hi:x;}
inline int sign(float f){return f<0?-1:1;}
inline float smooth(float f){return f*f*(3.f-2.f*f);}
inline float wave(unsigned t,unsigned half) {
    unsigned d=t%(half*2);
    return 2.f*smooth((d<half?d:2*half-d)/float(half))-1.f;
}
inline bool contact(Point p,float w,float h,const Body& b) {
    return mag(b.foot.x-p.x)<w+b.radius && b.foot.y<p.y+h && b.foot.y+b.height>p.y-h;
}

struct Shot {
    Point p,velocity;
    unsigned ticks;
};
struct State {
    Fight kind;
    unsigned age,hits,cooldown,defeat,cycle,round,stun,pose,time;
    int facing;
    Point boss,driver,drift;
    unsigned vanish[slabCount],slab,spells;
    Shot shot;
    Point bomb;
    float bombY;
    unsigned timer,rush,thrust,wallDelay;
    float shove;
    bool rising,pounding,done;

    void start(Fight f){
        *this={};
        kind=f;facing=-1;
        driver={120,60};
        boss={304,68};
    }
    Point platform(unsigned i)const {
        // Four platforms per row. They wrap outside the visible chamber.
        const unsigned lane=i/4;
        const unsigned column=(i%4)*176+lane*88;
        const unsigned pos=(column+704-age%704)%704;
        return {float(48+pos*.5f),lane?81.f:37.f};
    }
    bool visible()const {
        return kind!=Fight::None && !done && defeat<55 &&
               (kind!=Fight::Mage || cycle>0) &&
               !(cooldown && !defeat && (cooldown&4));
    }
    float showScale()const {
        if(defeat)return limit(1.f-(defeat-1)*.014f,.18f,1.f);
        if(kind==Fight::Mage && cycle<12)return cycle/12.f;
        if(kind==Fight::Mage && cycle>166)return (179-cycle)/13.f;
        return 1;
    }
    void damage(Output& out,const Body& b,Hazard type) {
        if(stun || b.invincible || defeat)return;
        stun=83;
        out.damage=type;
    }
    void hit(Output& out) {
        if(cooldown||defeat)return;
        ++hits;
        cooldown=75;
        shot={};timer=0;shove=0;
        out.send(boss,Signal::Hit,hits);
        pose=kind==Fight::Mage?4:2;time=0;
        if(hits==3)defeat=1;
    }
    bool stomp(Output& out,const Body& body,float top,float width){
        if(cooldown || mag(body.foot.x-boss.x)>width+body.radius)return false;
        if(body.foot.y<top-10 || body.foot.y>top+5 || body.vy>=0)return false;
        out.jump=body.jump?4.55f:3.7f;
        out.move=true;out.foot={body.foot.x,top+1};
        hit(out);
        return true;
    }
    void cast(Output& out,const Body& b,bool magic) {
        facing=sign(b.foot.x-boss.x);
        Point from={boss.x+facing*(magic?20:16),boss.y+(magic?22:15)};
        float dx=b.foot.x-from.x,dy=b.foot.y+b.height*.42f-from.y;
        float speed=magic?2.55f:2.08f+hits*.27f;
        float duration=limit((mag(dx)+.38f*mag(dy))/speed,24,105);
        shot={from,{dx/duration,dy/duration},135};
        out.send(from,magic?Signal::Cast:Signal::Fire);
    }
    void attack(Output& out,const Body& b,bool magic) {
        if(!shot.ticks)return;
        auto& p=shot.p;
        p.x+=shot.velocity.x;p.y+=shot.velocity.y;
        --shot.ticks;
        if(contact(p,7,7,b)){
            damage(out,b,magic?Hazard::Contact:Hazard::Fire);
            shot.ticks=0;
        }
        if(magic && shot.ticks)for(unsigned i=0;i<slabCount;++i) {
            Point block=platform(i);
            if(i==slab || vanish[i] || mag(p.x-block.x)>26 || mag(p.y-block.y+11)>11)continue;
            vanish[i]=217;
            shot.ticks=0;
            out.send(block,Signal::Spawn,spells++%4);
            break;
        }
        if(p.x<leftWall || p.x>rightWall || p.y<=3 || p.y>158)shot.ticks=0;
        if(!shot.ticks)out.send(p,Signal::Burst);
    }
    void ride(Output& out,const Body& b) {
        for(unsigned i=0;i<slabCount;++i) {
            if(vanish[i]){--vanish[i];continue;}
            Point q=platform(i);
            if(b.vy>0 || b.groundPound || mag(b.foot.x-q.x)>25+b.radius ||
               b.foot.y<q.y-8 || b.foot.y>q.y+1)continue;
            out.move=true;
            out.foot={limit(b.foot.x-.5f,leftWall+8,rightWall-8),q.y};
            if(b.boost)out.jump=4.36f;
        }
    }
    void mage(Output& out,const Body& b) {
        ride(out,b);
        if(cooldown) {
            if(cooldown==50){cycle=0;++round;out.send(boss,Signal::Warp);}
            if(cooldown>50)boss.y+=1.25f;
            return;
        }
        // Alternate tiers and choose a block that will stay in view during
        // the cast. The second half of a teleport always faces the player.
        if(!cycle){
            const unsigned first=(round&1)*4;
            float best=9999;
            for(unsigned i=first;i<first+4;++i) {
                Point p=platform(i);
                float score=mag(p.x-(first?320.f:286.f));
                if(vanish[i])score+=400;
                if(score<best){best=score;slab=i;}
            }
            vanish[slab]=0;
            out.send(platform(slab),Signal::Warp);
        }
        ++cycle;
        boss=platform(slab);
        facing=sign(b.foot.x-boss.x);
        pose=cycle<=40?1:cycle<69?0:cycle<123?2:cycle<153?3:cycle<169?0:5;
        time=cycle-(cycle<=40?1:cycle<69?41:cycle<123?69:cycle<153?123:cycle<169?153:169);
        if(cycle==69)out.send(boss,Signal::Charge);
        if(cycle==124)cast(out,b,true);
        attack(out,b,true);
        if(cycle>16 && cycle<169 && !stomp(out,b,boss.y+32,14) && cycle>=35 &&
           contact({boss.x,boss.y+13},10,13,b))damage(out,b,Hazard::Contact);
        if(cycle>=179){cycle=0;++round;out.send(boss,Signal::Warp);}
    }
    void fire(Output& out,const Body& b) {
        const unsigned period=185-hits*12;
        unsigned t=cycle++%period;
        float x=mid+109.f*wave(age+179,196);
        float y=54.f+18.f*wave(age+34,96);
        boss={x,y};
        if(!cooldown) {
            facing=sign(b.foot.x-x);
            pose=t<52?0:1;
            time=t<52?t:t-52;
            if(t==88 || (hits>0&&t==132))cast(out,b,false);
            attack(out,b,false);
            if(!stomp(out,b,y+24,16) && contact({x,y+3},14,16,b))damage(out,b,Hazard::Contact);
        }
    }
    void duel(Output& out,const Body& b) {
        if(!age)return;
        if(age%6==0) {
            const float h=8.f+float((age/6*23)%137);
            out.send({leftWall+2,h},Signal::Wall);
            out.send({rightWall-2,150-h},Signal::Wall);
        }
        if(thrust)--thrust;
        if(wallDelay)--wallDelay;
        if(!thrust && b.boost) {
            thrust=32;
            drift.x=(b.dx?b.dx:sign(boss.x-driver.x))*5.1f;
            drift.y=b.dy*3.2f;
            out.send(driver,Signal::Dash);
        }
        if(thrust<22) {
            drift.x=limit(drift.x*.89f+b.dx*.31f,-2.8f,2.8f);
            drift.y=limit(drift.y*.88f+b.dy*.32f,-2.65f,2.65f);
        }
        driver.x+=drift.x;
        driver.y=limit(driver.y+drift.y,18,119);
        if(driver.x<leftWall+14 || driver.x>rightWall-14){
            driver.x=limit(driver.x,leftWall+14,rightWall-14);
            drift.x=sign(mid-driver.x)*3.6f;
            if(!wallDelay){wallDelay=55;out.send(driver,Signal::Crash);damage(out,b,Hazard::Shock);}
        }
        out.move=out.seat=true;
        out.foot={driver.x,driver.y+9};
        if(cooldown) {
            boss.x+=(mid+(driver.x<mid?60:-60)-boss.x)*.053f;
            boss.y+=(66-boss.y)*.028f;
            return;
        }
        facing=sign(driver.x-boss.x);
        pose=0;time=age;
        if(shove) {
            boss.x+=shove;
            if(boss.x<leftWall+15 || boss.x>rightWall-15) {
                boss.x=limit(boss.x,leftWall+15,rightWall-15);
                out.send(boss,Signal::Crash);
                hit(out);
            }
            return;
        }
        if(rush)--rush;
        if(++cycle%(150-hits*15)==0){rush=27;out.send(boss,Signal::Dash);}
        boss.x=limit(boss.x+facing*(rush?3.4f:.64f+hits*.12f),leftWall+16,rightWall-16);
        boss.y+=limit(driver.y-boss.y,-.78f,.78f);
        if(mag(boss.x-driver.x)>30 || mag(boss.y-driver.y)>30)return;
        const int direction=sign(boss.x-driver.x);
        float impact=drift.x*direction;
        // A wall bounce alone should never count as an attack. Require an
        // intentional ram or the active part of a dash.
        if(thrust>=18 || (b.dx==direction && impact>1.7f && !rush)){
            shove=direction*(impact>1?5.35f:4.85f);
            drift.x=-direction*2.15f;
        }else{
            drift.x=-direction*4.f;drift.y=sign(driver.y-boss.y)*1.7f;
            boss.x=limit(boss.x+direction*11,leftWall+16,rightWall-16);
        }
        thrust=16;
        rush=0;
        out.send(driver,Signal::Crash);
    }
    void bombard(Output& out,const Body& b) {
        if(cooldown)return;
        facing=sign(b.foot.x-boss.x);
        ++cycle;
        pose=0;time=age;
        // Junior drops the bomb first. A hip attack on the deck sends it
        // straight up, so timing the pass above the bomb matters.
        if(!timer){
            boss.x+=(mid-boss.x)*.026f;
            boss.y=87.f+5*wave(age,85);
            if(cycle>=65) {
                timer=1;cycle=0;
                bomb={boss.x,67};
                bombY=-.5f;rising=false;
                out.send(bomb,Signal::Bomb);
            }
            return;
        }
        ++timer;
        if(timer>40 && !rising)boss.x=mid+96.f*wave(timer+36,148);
        if(timer>90 && timer<200){pose=1;time=timer-90;}
        if(timer==129 || (hits>0&&timer==229))cast(out,b,false);
        attack(out,b,false);
        const bool land=b.groundPound && b.foot.y<=5;
        if(!rising && land && !pounding && bomb.y<=15) {
            rising=true;bombY=6.4f;
            out.send(bomb,Signal::Launch);
        }
        pounding=land;
        bomb.y+=bombY;bombY-=.18f;
        if(bomb.y<13){bomb.y=13;bombY=0;rising=false;}
        if(rising && bomb.y>=boss.y-31 && mag(bomb.x-boss.x)<=37){
            out.send(bomb,Signal::Burst);
            cycle=0;hit(out);
            return;
        }
        if(!rising && contact(bomb,11,13,b))damage(out,b,Hazard::Contact);
        if(timer>365 && !rising) {
            out.send(bomb,Signal::Burst);
            if(contact(bomb,33,38,b))damage(out,b,Hazard::Fire);
            timer=cycle=0;
        }
    }
    Output step(const Body& b) {
        Output out{};
        if(kind==Fight::None || done)return out;
        ++age;
        if(stun)--stun;
        if(defeat){
            ++defeat;
            ++time;
            boss.y+=3.3f-defeat*.16f;
            if(defeat==42)out.send(boss,Signal::Finish);
            if(defeat>=123)out.clear=true;
            return out;
        }
        if(cooldown) {
            --cooldown;++time;
            if(!cooldown)cycle=0;
        }
        switch(kind){
            case Fight::Mage:mage(out,b);break;
            case Fight::Fire:fire(out,b);break;
            case Fight::Duel:duel(out,b);break;
            case Fight::Bomb:bombard(out,b);break;
            default:break;
        }
        return out;
    }
};
} // namespace exclusive
