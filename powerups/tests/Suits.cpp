// Build as a standalone C++17 test. No game, emulator or assets required.
#include <cassert>
#include <cmath>
#include <initializer_list>
#include <cstdio>
#include "../src/SuitCore.hpp"
#include "../src/Reserve.hpp"
using namespace outfit;
static bool near(float x,float y) { return std::fabs(x-y)<.001f; }
struct Step {
    Moves m{};
    Contact c{};
    unsigned raw=0,held=0,edge=0;
    explicit Step(Form f=Plain) {m.reset(f);c.facing=1;}
    void tick(unsigned input=0) {
        held=input;edge=input&~raw;raw=input;
        m.controls(c,held,edge);m.update(c);
        assert(std::isfinite(m.x) && std::isfinite(m.y));
    }
    void run(int n,unsigned k=0) {while(n--)tick(k);}
};
static void spins() {
    for(auto form:{Plain,Ice,Penguin})for(int dir:{1,-1}) {
        Step s(form);
        s.c.facing=dir;s.c.floor=true;
        s.tick(Shake);
        assert((s.held&Jump) && (s.edge&Jump) && !(s.held&Shake));
        assert(s.m.mode==Spin && s.m.event==SpinStart && s.m.setY && near(s.m.y,3.227f));
        s.c.floor=false;
        for(int i=2;i<=30;++i) {
            s.tick(i==12?Shake:0);
            assert(s.m.volley==(i==9?dir:i==15?-dir:0));
            assert(s.m.mode==(i<30?Spin:Free));
        }
        assert(!s.m.turn && s.m.freeShot());
        s.c.dy=-2;s.tick(Shake);
        assert(s.m.mode==Twirl && s.m.event==AirTurn && near(s.m.y,-.35f));
        s.run(12);assert(s.m.mode==Free);
        s.tick(Shake);assert(s.m.mode==Free);
        s.run(17);s.tick(Shake);assert(s.m.mode==Twirl);
        s.c.floor=true;s.tick();assert(s.m.mode==Free);
        s.run(33);s.tick(Shake);s.c.floor=false;
        s.c.head=true;s.tick();assert(s.m.mode==Free);
    }
    for(int flag=0;flag<4;flag++) {
        Step s;
        s.c.floor=true;s.c.blocked=flag==0;s.c.head=flag==1;s.c.wet=flag==2;
        s.tick(Shake|(flag==3?unsigned(Down):0));
        assert(s.m.mode==Free && s.m.event==Quiet && !s.m.volley);
    }
    puts("PASS  ground spin, opposite volleys on 9 and 15, twirl, cooldown and blocked controls");
}

static void rotor() {
    Step s(Propeller);
    s.c.floor=true;s.tick(Shake);assert(s.m.mode==Rise && s.m.spent && s.m.event==Launch);
    assert(!s.m.freeShot() && s.m.remaining==37 && s.m.rotor>0);
    s.c.floor=false;s.run(36,Right);
    assert(s.m.mode==Rise && near(s.m.y,3) && near(s.m.x,2.5f));
    s.tick(Right);assert(s.m.mode==Glide);
    s.run(55);assert(near(s.m.y,-1.25f) && !s.m.fast);
    s.tick(Shake);assert(s.m.event==Gust && s.m.fast && near(s.m.y,-1));
    s.tick(Right|Down);
    assert(s.m.mode==Drill && s.m.event==Dive && !(s.held&Right));
    s.run(17);assert(near(s.m.y,-6) && near(s.m.x,0));
    s.c.floor=true;s.tick();
    assert(s.m.mode==Land && s.m.event==DrillHit && !s.m.spent);
    s.run(12);assert(s.m.mode==Free);
    s.c.floor=false;s.tick(Jump);
    assert(s.m.mode==Rise && s.m.remaining==49);
    s.run(20,Right);assert(near(s.m.y,2.5f));
    s.c.right=true;s.tick(Right);assert(near(s.m.x,0));
    s.tick();assert(s.m.mode==Rise && s.m.y>0);
    s.c.wallSlide=true;s.tick(Jump|Right);
    assert(s.edge&Jump);
    s.c.wallSlide=false;s.c.wallJump=true;s.tick(Jump);
    assert(s.m.mode==Free && !s.m.setX && !s.m.setY && s.m.event==Quiet);
    s.c.wallJump=false;s.c.right=false;
    s.c.swim=s.c.wet=true;s.tick();s.tick(Shake|Jump);
    assert(s.m.mode==Free && !s.m.spent && !s.m.setY && !s.m.freeShot());
    s.c.wet=s.c.swim=false;s.tick();s.tick(Shake);
    s.c.head=true;s.tick();assert(s.m.mode==Glide && s.m.y<0);
    s.m.reset(Plain);assert(!s.m.flying() && !s.m.turn && s.m.freeShot());
    puts("PASS  ground and air boosts, glide, gust, wall kick priority, solid roofs, drill, landing and water entry");
}

static void slides() {
    for(int dir:{-1,1}) {
        unsigned forward=dir<0?Left:Right;
        Step s(Penguin);s.c.floor=true;s.c.facing=dir;s.c.dx=dir*.8f;
        s.tick(Down|forward);assert(!s.m.sliding());
        s.c.dx=dir*2.6f;s.tick(Down|forward|Run);
        assert(s.m.sliding() && s.m.event==BellyStart && !s.m.freeShot());
        s.run(11,Down|forward);assert(s.m.x*dir>3.3f);
        float speed=s.m.x;s.c.ice=true;s.tick(Down|forward);
        assert(near(speed*dir-.005f,dir*s.m.x));
        s.c.floor=s.c.ice=false;s.c.dy=-2;
        s.tick(Down|forward);assert(!s.m.onWater && s.m.heldJump);
        s.c.wet=s.c.surface=true;s.tick(Down|forward);
        assert(s.m.onWater && !s.m.heldJump);
        s.c.swim=true;s.tick(Down|forward);assert(s.m.sliding());
        s.tick(Down|Jump|forward);assert(s.m.skipping && !s.m.onWater && s.m.setY);
        assert(s.m.event==Skip && near(s.m.y,3.627f));
        s.c.swim=s.c.wet=s.c.surface=false;
        float height=0;
        while(s.m.skipping) {
            height+=s.m.y;s.c.dy=s.m.y;s.tick(Jump|forward);assert(s.m.age<80);
        }
        assert(height>54 && height<66);
        s.c.floor=true;s.tick(Down|forward);assert(s.m.sliding());
        s.c.right=dir>0;s.c.left=dir<0;s.tick(Down|forward);
        assert(!s.m.sliding() && !s.m.setX);
    }
    Step t(Penguin);t.c.floor=true;t.c.dx=2;t.run(10,Right|Down);
    t.tick(Left);assert(t.m.mode==Free);
    puts("PASS  slide threshold, ice drag, water contact before swim, surface jump, reversal and wall stops");
    for(int dir:{1,-1}) {
        const unsigned forward=dir>0?Right:Left;
        const unsigned back=dir>0?Left:Right;
        Step p(Penguin);p.c.floor=true;p.c.facing=dir;
        p.c.dx=dir*2.64f;p.run(18,forward|Run);assert(!p.m.sliding());
        p.c.dx=dir*2.71f;p.run(10,forward);assert(!p.m.sliding());
        p.run(6,forward|Run|Jump);assert(!p.m.sliding());
        p.run(2,forward|Run);assert(!p.m.sliding());
        p.tick(forward|Run);assert(p.m.sliding() && p.m.event==BellyStart);
        p.run(30,forward|Run);assert(near(dir*p.m.x,3.65f));
        float previous=p.m.x;
        for(int i=0;i<15;++i) {
            p.tick();
            assert(p.m.sliding() && (previous-p.m.x)*dir>0 && (previous-p.m.x)*dir<.11f);
            previous=p.m.x;
        }
        p.tick();assert(!p.m.sliding());
        p.run(4,forward|Run);assert(p.m.sliding());
        p.tick(back|Run);assert(!p.m.sliding());
        Step fire(Plain);fire.c=p.c;fire.run(16,forward|Run);assert(!fire.m.sliding());
    }
    puts("PASS  Penguin auto-slide at speed in both directions, coast, cancel and no auto-slide for Fire");
}

static void jumpControl() {
    for(int dir:{1,-1}) for(bool down:{false,true}) {
        const unsigned forward=dir>0?Right:Left;
        const unsigned drive=forward|Run|(down?Down:0);
        Step s(Penguin);s.c.floor=true;s.c.dx=dir*2.82f;s.c.facing=dir;
        s.run(8,drive);assert(s.m.sliding());
        auto arc=[&](int hold) {
            Step t=s;
            t.tick(drive|Jump);
            assert(t.m.event==Skip && (t.edge&Jump) && !(t.held&Down));
            assert(t.m.setX && !t.m.setY && !t.m.skipping);
            t.c.floor=false;
            // Feed the measured Gold running jump back into the hook.
            // The hook must preserve the engine's velocity on every tick.
            float high=0,height=0;t.c.dy=3.867f;
            for(int i=1;i<45;++i) {
                height+=t.c.dy;
                if(height>high)high=height;
                t.tick(drive|(i<hold?Jump:0));
                assert(!t.m.setY && !t.m.skipping && t.m.heldJump && t.m.x*dir>2.7f);
                assert(bool(t.held&Jump)==(i<hold));
                t.c.dy-=i>=hold || i>=26?.34f:i<22?.06f:.25f;
            }
            t.c.floor=true;t.tick(drive);assert(!t.m.heldJump && t.m.sliding());
            return high;
        };
        float low=arc(2),mid=arc(9),high=arc(35);
        assert(low<30 && mid>low+10 && high>mid+10 && high>75);
        s.c.floor=false;s.c.wet=s.c.surface=true;s.c.dy=-.1f;
        s.tick(drive);assert(s.m.onWater);
        Step ceiling=s;
        ceiling.c.head=true;ceiling.tick(drive|Jump);assert(!ceiling.m.setY);
        s.tick(drive|Jump);assert(s.m.setY && s.m.skipping);
        s.c.wet=s.c.surface=false;s.c.dy=s.m.y;
        s.tick(drive);assert(!s.m.setY && !s.m.skipping);
        s.tick(drive|Jump);assert(!s.m.setY && !s.m.skipping);
    }
    puts("PASS  Penguin slide keeps native tap, medium and held jumps, no second boost or ceiling lift");
}

static void swimming() {
    for(int x=-1;x<=1;x++)for(int y=-1;y<=1;y++) {
        Step s(Penguin);s.c.swim=s.c.wet=true;
        unsigned keys=(x<0?Left:x>0?Right:0)|(y<0?Down:y>0?Up:0);
        s.run(64,keys);assert(s.m.mode==Paddle && s.m.freeShot());
        float f=x&&y?.707107f:1;
        assert(near(s.m.x,1.5f*x*f) && near(s.m.y,1.2f*y*f));
        s.tick(keys|Jump);
        assert(!(s.edge&Jump) && !(s.held&Jump) && s.m.event==Stroke);
        s.run(21,keys);
        assert(near(s.m.x,x||y?2.4f*x*f:2.4f) && near(s.m.y,2*y*f));
        s.run(100);assert(near(s.m.x,0) && near(s.m.y,0));
        s.c.floor=true;s.run(12,Down);assert(s.m.y==0);
        s.c.surface=true;s.tick(Jump|Up);
        assert((s.edge&Jump) && !s.m.setY);
        s.c.swim=s.c.wet=s.c.surface=false;s.tick();
        assert(s.m.mode==Free);
    }
    puts("PASS  neutral and eight swimming directions, paddle, braking, floor and surface jump");
}

static void transitions() {
    unsigned seed=763737;
    auto next=[&](){seed=seed*1664525u+1013904223u;return seed>>9;};
    Step s;
    for(unsigned i=0;i<200000;++i) {
        if(next()%157==0)s.m.reset(Form(next()%4));
        Contact& c=s.c;
        c.floor=next()%8==0;c.left=next()%59==0;c.right=next()%61==0;
        c.head=next()%71==0;c.ice=next()%4==0;c.blocked=next()%97==0;
        c.swim=next()%21==0;c.wet=c.swim || next()%8==0;c.surface=c.wet && next()%2;
        c.dx=int(next()%9)-4;c.dy=int(next()%9)-4;c.facing=next()%2?1:-1;
        s.tick(next()&127);
        const auto& m=s.m;
        if(c.blocked)assert(m.mode==Free && !m.setX && !m.setY && !m.volley);
        assert(!m.flying() || m.form==Propeller);
        assert(!(m.sliding() || m.mode==Paddle) || m.form==Penguin);
        assert(m.mode!=Paddle || c.swim);
        assert(!m.onWater || (m.sliding() && c.surface));
        assert(!m.volley || (m.age==9 || m.age==15));
        assert(m.turn<65536 && m.rotor<65536);
        assert(!m.setY || (m.y>=-6 && m.y<=4));
    }
    puts("PASS  200000 deterministic mixed input and contact frames");
}
static void inventory() {
    reserve::Box box{};
    for(auto form:{Ice,Penguin,Propeller,Plain}) {
        auto gift=reserve::outgoing(2,form);
        assert(gift.id==1 && gift.form==form);
        box.replace(gift.form);
        box.sync(1);
        box.finishRoom();
        assert(box.display()==form);
        box.release(500);
        assert(box.stored==Plain && box.display()==form);
        for(int n=0;n<32;++n)box.tick();
        assert(box.display()==Plain);
        assert(box.find(500)==form && box.find(501)==Plain);
        box.forget(500);
        assert(!box.flying());
    }
    assert(reserve::outgoing(4,Plain).id==6 && reserve::outgoing(6,Plain).id==7);
    for(unsigned p:{0,1,3,5,7})assert(reserve::outgoing(p,Plain).id==9);
    box.replace(Ice);box.release(1);box.replace(Propeller);box.release(2);
    assert(box.find(1)==Ice && box.find(2)==Propeller);
    box.replace(Penguin);box.release(1);
    assert(box.find(1)==Penguin && box.find(2)==Propeller);
    box.replace(Penguin);box.finishRoom();
    assert(!box.flying() && box.stored==Penguin);
    box.sync(9);assert(box.display()==Plain);
    puts("PASS  custom reserve IDs, simultaneous drops, icon exit timing, ID reuse, room carry and clear");
}
int main() {spins();rotor();slides();jumpControl();swimming();transitions();inventory();}
