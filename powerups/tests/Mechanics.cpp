#include "Range.hpp"
#include "../src/Terrain.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace range;
void play(Range& g,int frames,int buttons=0,int pressed=0) {
    for(int i=0;i<frames;++i) g.run(buttons,i==0?pressed:0);
}
void handReleases() {
    for(int dir=-1;dir<=1;dir+=2) {
        Range g{};g.init(0);g.count=0;
        Player& a=g.p;
        auto& sim=g.s;
        const float x=a.body.x+dir*16.25f,y=a.body.y+13.375f;
        assert(!a.fromHand(x,y,-dir) && !a.fromHand(x,y,0));
        assert(!a.fromHand(x+dir*72,y,dir) && !a.fromHand(x,y+52,dir));
        assert(!a.fromHand(std::numeric_limits<float>::quiet_NaN(),y,dir));
        assert(!a.handRelease && a.fromHand(x,y,dir) && a.facing==dir);
        assert(sim.canWindUp(false) && sim.canWindUp(true));
        assert(sim.fire(a));
        const auto& orb=sim.shots[0];
        assert(orb.drawX()==x && orb.drawY()==y && orb.direction==dir);
        assert(sim.canWindUp(false) && !sim.canWindUp(true));
        sim.delay=0;assert(sim.fire(a));
        assert(!sim.canWindUp(false) && !sim.canWindUp(true));
        sim.shots[0].life=0;
        assert(sim.canWindUp(false) && !sim.canWindUp(true));
        sim.motion.active=true;assert(!sim.canWindUp(false));
    }
    puts("PASS  hand release coordinates, rejected positions and two-slot throw gate");
}
int main() {
    handReleases();
    const auto tile=[](int tag,int slope,float x,float y) {
        return sampleTile(0x100000000ull+(unsigned(slope)<<16)+tag,x,y);
    };
    assert(tile(11,0,3,3)==Tile::Air && tile(11,0,15,4)==Tile::Solid);
    assert(tile(11,1,4,15)==Tile::Solid && tile(11,1,12,3)==Tile::Air);
    assert(tile(12,0,3,14)==Tile::Air && tile(12,0,15,2)==Tile::Solid);
    assert(tile(12,1,15,14)==Tile::Air && tile(12,1,3,2)==Tile::Solid);
    assert(tile(11,2,8,8)==Tile::Air && tile(11,3,24,8)==Tile::Solid);
    assert(tile(11,11,8,12)==Tile::Air && tile(11,14,56,12)==Tile::Solid);
    assert(tile(11,19,8,12)==Tile::Air && tile(11,26,120,12)==Tile::Solid);
    assert(tile(11,6,5,7)==Tile::Solid && tile(11,7,5,7)==Tile::Air);
    for(unsigned j=0;j<5;j++)
        assert(sampleTile(static_cast<unsigned long long>(j)<<32,7,3)==Tile(j));
    puts("PASS  floor and ceiling slopes and one-way tile classes");
    Range g{};
    g.init(0);
    g.count=0; for(auto& f:g.d) f={};
    assert(g.s.fire(g.p)); assert(!g.s.fire(g.p));
    play(g,10); assert(g.s.shots[0].bounced && g.s.shots[0].dy>0);
    assert(g.s.fire(g.p)); play(g,10); assert(!g.s.fire(g.p));
    play(g,34); assert(g.s.shots[0].life==0 && g.s.shots[1].life>0);
    puts("PASS  shot limit, cooldown, one bounce and second impact");
    g.init(0);
    g.count=0; for(auto& f:g.d)f={};
    assert(g.s.fire(g.p));
    auto& track=g.s.shots[0];
    float lastX=0,lastY=0;
    for(int i=0;i<32;i++) {
        play(g,1);
        assert(track.life>0 && track.count==unsigned(i<4?i:4));
        if(i) assert(track.past(1).x==lastX && track.past(1).y==lastY);
        lastX=track.drawX();lastY=track.drawY();
    }
    assert(track.bounced);
    play(g,60);
    assert(!track.life && g.s.fire(g.p) && !track.count);
    puts("PASS  four true trail samples through a bounce and no residual trail on a new shot");
    g.init(0); g.p.facing=-1; play(g,7,0,Range::Shoot);
    assert(!g.s.shots[0].life && g.burstIndex==1);
    puts("PASS  shot shatters against wall");
    g.init(0); play(g,14,0,Range::Shoot);
    assert(g.captures==1 && g.s.blocks[0].phase==Phase::Rest && g.d[0].frozen);
    assert(!g.s.freeze(g,g.d[0].t)); assert(g.s.blocks[0].solid());
    play(g,g.s.blocks[0].time-warning);
    assert(g.s.blocks[0].cracking()); play(g,warning);
    assert(g.thawed==1 && !g.d[0].frozen && !g.d[0].gone && !g.s.busy());
    std::printf("PASS  freeze, duplicate prevention, warning and thaw (%d ticks)\n", lifetime);
    g.init(0); play(g,12,0,Range::Shoot); play(g,20,Range::Right|Range::Grab);
    assert(g.s.carrying() && !g.s.blocks[0].solid() && !g.s.fire(g.p));
    play(g,1);assert(g.s.blocks[0].phase==Phase::Held);
    for(int i=0;i<25 && g.s.carrying();i++)play(g,1);
    assert(g.s.blocks[0].phase==Phase::Sliding && g.s.motion.released);
    play(g,72);
    assert(g.defeats==2 && g.smashed==1 && !g.s.busy());
    puts("PASS  pick up, suppress held shot, throw, two hits and wall break");
    g.init(0); play(g,12,0,Range::Shoot); play(g,30,Range::Right);
    assert(absval(g.p.body.x-51.5f)<.1f);
    play(g,9,Range::Right,Range::Jump); play(g,34);
    assert(g.grounded && g.p.body.y==16);
    play(g,4,0,Range::Jump); play(g,5,0,Range::Pound);
    assert(g.smashed==1 && g.d[0].gone);
    puts("PASS  side collision, ride and ground pound");
    g.init(1); play(g,23,0,Range::Shoot);
    assert(g.captures && g.s.blocks[0].phase==Phase::Hover);
    play(g,g.s.blocks[0].airTime); assert(g.s.blocks[0].phase==Phase::Falling);
    play(g,30); assert(g.s.blocks[0].phase==Phase::Rest);
    puts("PASS  suspended target drops and lands");
    g.init(2); play(g,115,0,Range::Shoot);
    assert(g.captures && g.s.blocks[0].phase==Phase::Buoyant);
    assert(absval(g.s.blocks[0].body.y-31.f)<=5.01f);
    play(g,600); assert(g.thawed==0 && g.s.blocks[0].solid());
    g.s.clear(g); assert(g.thawed==1 && !g.s.busy());
    puts("PASS  rises to waterline, stays frozen, clears on exit");
    g.init(0); g.d[0].t.kind=Kind::Heavy;
    play(g,10,0,Range::Shoot); assert(g.captures);
    play(g,16,Range::Right|Range::Grab); assert(g.grabbed==0 && g.thawed==1);
    g.init(0); g.d[0].t.kind=Kind::Immune;
    play(g,16,0,Range::Shoot); assert(!g.captures && !g.s.shots[0].life);
    puts("PASS  heavy short stun and immune target");
    g.init(0); g.s.freeze(g,g.d[0].t); g.d[0].gone=true; play(g,1);
    assert(!g.s.busy() && !g.thawed && !g.smashed);
    puts("PASS  disappears safely when owner is gone");
    g.init(0); for(int i=0;i<maxBlocks;++i) {
        Target t={i+1,Kind::Walk,{float(i*28),0,6,12}};
        assert(g.s.freeze(g,t));
    }
    assert(!g.s.freeze(g,Target{7,Kind::Walk,{100,0,6,12}}));
    g.s.clear(g); assert(!g.s.busy() && g.thawed==6);
    puts("PASS  fixed capacity and cleanup");
    // Exercise actual frame transitions without the range controller.
    struct Pool: Range {
        float roof;
        bool poison;
        Tile tile(float x,float y) const {
            if(roof>0 && y>=roof)return Tile::Solid;
            return Range::tile(x,y);
        }
        bool hostileLiquid(const Box&) const {return poison;}
        Block& captureAt(Kind k,float height) {
            init(0);d[0].t.kind=k;d[0].t.body.y=height;
            assert(s.freeze(*this,d[0].t));return s.blocks[0];
        }
        void steps(int n) {while(n--)s.tick(*this,p);}
    } t{};
    auto& sample=t.captureAt(Kind::Walk,0);
    t.p.body.x=52;t.p.hold=true;t.steps(690);
    assert(t.s.carrying() && !t.s.fire(t.p) && sample.time==lifetime);
    assert(absval(sample.body.x-t.p.body.x)<.01f);
    assert(sample.body.y>=t.p.body.top());
    t.p.facing=-1;t.steps(1);
    assert(absval(sample.body.x-t.p.body.x)<.01f);
    t.p.facing=1;
    t.p.vx=2;t.p.hold=false;t.steps(1);
    assert(t.s.motion.startThrow && t.s.motion.action==Act::Throw);
    t.steps(4);assert(t.s.carrying() && !t.s.fire(t.p));
    t.steps(1);assert(t.s.motion.released && t.s.motion.wind==5);
    assert(sample.phase==Phase::Sliding && sample.dx>4 && sample.dy<0);
    t.steps(6);assert(absval(sample.dx-4)<.1f);
    t.captureAt(Kind::Walk,0);sample.body.r=16;sample.body.h=48;
    assert(!sample.liftable());sample.body.h=47;assert(sample.liftable());
    puts("PASS  held timer, running throw momentum and exact carry weight limit");

    t.captureAt(Kind::Fly,24);t.steps(79);
    assert(!sample.cracking() && sample.phase==Phase::Hover);
    t.steps(1);assert(sample.cracking());t.steps(39);assert(sample.phase==Phase::Hover);
    t.steps(1);assert(sample.phase==Phase::Falling);t.steps(6);
    assert(t.smashed==1 && t.thawed==0);
    t.captureAt(Kind::Fly,23);t.steps(135);assert(sample.phase==Phase::Rest);
    t.captureAt(Kind::Bill,40);assert(sample.liftable());
    t.captureAt(Kind::Fly,40);assert(!sample.liftable());
    t.captureAt(Kind::Cruise,40);sample.dx=-1.5f;t.steps(5);
    assert(sample.body.x==58.5f && !sample.canBreak());t.steps(25);assert(t.thawed==1);
    puts("PASS  air warning, 24-pixel shatter threshold and both Bill behaviors");

    Kind anchors[]={Kind::Rooted,Kind::Attached,Kind::Swarm,Kind::Large};
    for(auto k:anchors) {
        t.captureAt(k,0);assert(!sample.liftable());
        t.p.body.x=66;t.p.body.y=sample.body.top();t.p.pound=true;
        t.steps(1);assert(t.smashed==1);
    }
    t.captureAt(Kind::Walk,36);t.p.body={66,15,6,21};t.p.vy=2.f;t.steps(1);
    assert(t.smashed==1);
    t.captureAt(Kind::Walk,0);t.p.body.x=65;t.p.invincible=true;t.steps(1);
    assert(t.smashed==1);
    Kind effects[]={Kind::Quench,Kind::Fire,Kind::Geyser};
    for(auto k:effects) {
        t.init(0);t.d[0].t.kind=k;
        assert(t.s.freeze(t,t.d[0].t) && t.defeats==1 && !t.s.busy());
    }
    t.init(0);t.poison=true;t.p.shoot=true;t.steps(1);
    assert(!t.s.shots[0].life && t.burstIndex==1);t.poison=false;
    puts("PASS  roots, heavy blocks, head bump, Star, quenching and hostile liquid");

    t.init(2);assert(t.s.freeze(t,t.d[0].t));float initial=sample.body.y;
    t.steps(30);assert(sample.dip==0 && sample.body.y<initial-7 && sample.body.y>initial-8);
    t.steps(15);assert(sample.dy>.7f);t.steps(100);
    float lo=50,hi=-50;
    for(int i=0;i<105;++i) {t.steps(1);lo=minf(lo,sample.body.y);hi=maxf(hi,sample.body.y);}
    assert(lo>=25.99f && lo<26.1f && hi>35.9f && hi<=36.01f);
    t.p.body.x=sample.body.x;t.p.body.y=sample.body.top();t.p.pound=true;t.steps(1);
    assert(sample.active() && !sample.canBreak() && sample.waterPush>=4.5f);
    t.p.pound=false;t.p.body.x=26;t.steps(1200);
    assert(t.thawed==0 && t.smashed==0 && sample.waterPush==0 && sample.solid());
    t.init(2);t.roof=43;assert(t.s.freeze(t,t.d[0].t));t.steps(150);
    assert(t.smashed==1 && t.thawed==0);t.roof=0;
    puts("PASS  initial water dip, rise, five-pixel bob, ground-pound rebound and ceiling shatter");

    t.captureAt(Kind::Swim,12);t.level=2;
    sample.phase=Phase::Buoyant;
    sample.ridden=true;
    assert(sample.riderSpeed()==.3f);
    sample.body.r=15; sample.body.h=20; assert(sample.riderSpeed()==.35f);
    sample.body.r=16; sample.body.h=48; assert(sample.riderSpeed()==.425f);
    sample.body.r=32; assert(sample.riderSpeed()==.8f);
    sample.body.r=8;sample.body.h=16;
    t.p.body.x=sample.body.x;
    for(int i=0;i<12;i++) {
        t.p.body.y=sample.body.top();
        t.steps(1);assert(sample.dy>0 && sample.dy<=.3f);
    }
    t.p.body.y=sample.body.top();
    t.roof=t.p.body.top()+2;
    float start=sample.body.y;
    t.steps(1);assert(sample.body.y<start && sample.active());
    t.roof=0;t.p.body.x=26;t.steps(25);
    assert(sample.active() && sample.body.y>start);
    puts("PASS  four rider weights, overhead clearance and recovery");

    t.captureAt(Kind::Walk,0);t.p.body.x=52;t.p.hold=true;t.steps(1);
    assert(t.s.carrying()); t.level=2;t.p.swim=true;t.p.hold=false;t.steps(18);
    assert(t.s.motion.lifting() && t.s.carrying());t.steps(1);
    assert(t.s.motion.action==Act::SwimThrow && t.s.motion.startThrow);t.steps(11);
    assert(t.s.carrying() && !t.s.motion.released);t.steps(1);
    assert(t.s.motion.released && t.s.motion.wind==12);
    assert(sample.phase==Phase::Diving && !sample.canBreak() && !sample.liftable());
    assert(t.burstIndex==1 && sample.dx>2.9f);
    float entry=sample.body.x;
    t.steps(19);assert(sample.dx>0 && sample.dx<2 && sample.body.x>entry+30);
    t.steps(190);assert(sample.phase==Phase::Buoyant && sample.dx==0 && sample.body.y>25);
    t.captureAt(Kind::Walk,0);t.poison=true;t.steps(1);
    assert(sample.phase==Phase::Melting && !sample.solid() && !sample.liftable());
    t.steps(30);assert(t.d[0].gone && !sample.active() && t.smashed==0);
    t.poison=false;
    t.init(2);t.d[0].gone=true;t.p.body.y=55;assert(t.s.fire(t.p));t.steps(9);
    assert(t.s.shots[0].wet && t.burstIndex==1);
    t.steps(2);assert(t.burstIndex==1);
    puts("PASS  thrown dive, slowing drift, hostile liquid melt and single splash on entry");

    t.captureAt(Kind::Walk,0);t.p.body.x=52;t.p.hold=true;t.steps(1);
    assert(t.s.motion.startLift && t.s.motion.locked() && sample.body.x==66);
    t.steps(15);assert(t.s.motion.age==15 && t.s.motion.locked());
    assert(absval(sample.body.y-14.f)<.001f && sample.body.x==52);
    t.steps(3);assert(!t.s.motion.locked());
    t.steps(12);assert(absval(sample.body.y-28.f)<.001f);
    t.steps(10);assert(t.s.motion.action==Act::Wait);
    t.p.idle=-1;t.steps(1);assert(t.s.motion.action==Act::WaitL);
    t.p.idle=1;t.steps(1);assert(t.s.motion.action==Act::WaitR);
    t.p.facing=-1;t.p.vx=-1.5f;t.steps(2);assert(t.s.motion.action==Act::Walk && t.s.motion.frame==3.f);
    t.p.air=true;t.p.vy=2.f;t.steps(1);assert(t.s.motion.air && t.s.motion.action==Act::WaitR);
    t.p.hold=false;t.steps(5);assert(t.s.carrying() && sample.body.x==52);
    t.steps(1);assert(sample.body.x<52 && sample.dx<0 && !sample.solid());
    t.steps(6);assert(sample.active() && sample.solid());
    t.steps(9);assert(!t.s.motion.active);
    puts("PASS  spin, rising midpoint, movement lock, three holds, walk, jump and left throw clearance");

    t.captureAt(Kind::Walk,0);t.p.body.x=52;t.p.hold=true;t.p.shortForm=true;t.steps(42);
    assert(sample.body.y==16);
    t.p.canGrab=false;t.steps(1);
    assert(!t.s.motion.active && sample.phase==Phase::Falling && !sample.solid());
    t.steps(22);assert(sample.solid() && sample.phase==Phase::Rest);
    t.captureAt(Kind::Walk,0);t.p.body.x=52;t.p.hold=true;t.steps(32);
    t.roof=sample.body.top()+.2f;t.p.body.y+=1;t.steps(1);t.roof=0;
    assert(!t.s.motion.active && !sample.active() && t.smashed==1);
    puts("PASS  small height, carry interruption and ceiling impact");

    t.captureAt(Kind::Walk,0);t.p.body.x=52;t.p.hold=true;t.steps(41);
    t.d[1].t.body={94,21,7,13};
    t.level=2;t.p.swim=true;t.p.swimming=true;t.p.air=true;t.p.hold=false;
    t.steps(1);
    assert(t.s.motion.released && t.s.motion.startThrow && !t.s.motion.active);
    assert(sample.phase==Phase::Diving && !sample.solid());
    t.steps(14);assert(t.defeats==1 && t.d[1].gone && sample.phase==Phase::Diving);
    t.steps(76);assert(sample.phase==Phase::Buoyant && sample.solid() && !sample.liftable());
    Motion m{};
    float v=-1.5f;
    for(int i=0;i<60;++i)v=m.buoyancy(36,v-.03f,false,false);
    assert(v==1.f);v=m.buoyancy(-1,v,false,false);assert(v<.9f && v>.8f);
    assert(m.buoyancy(.05f,.04f,true,false)==0.f);
    assert(m.buoyancy(5,1.8f,false,true)>1.7f);
    puts("PASS  instant swim release, submerged hit, resurfacing, buoyancy and paddle override");

    t.init(2);t.d[0].t.kind=Kind::SpinyFish;assert(t.s.freeze(t,t.d[0].t));
    t.steps(55);assert(sample.dy<=.5f && sample.dy>0);
    t.steps(94);assert(sample.cracking());t.steps(1);assert(t.thawed==1);
    t.init(2);t.d[0].t.kind=Kind::Urchin;assert(t.s.freeze(t,t.d[0].t));t.steps(210);
    assert(sample.phase==Phase::Sinking && !sample.solid());
    float last=sample.body.y;t.steps(10);assert(sample.body.y<last);t.steps(80);
    assert(t.thawed==1 && !t.smashed && !sample.active());
    puts("PASS  temporary Spiny Cheep Cheep freeze and delayed Urchin descent");
    unsigned rng=123789;
    for(int stage=0;stage<3;++stage) {
        for(int j=0;j<40;++j) {
            g.init(stage);
            for(int i=0;i<600;++i) {
                rng=rng*1664525u+1013904223u;
                g.run((rng>>26)&63,((rng>>14)&63)&((rng>>20)&63));
                int held=0, active=0, frozen=0;
                for(auto& b:g.s.blocks) if(b.active()) {
                    ++active; held+=b.phase==Phase::Held;
                    assert(b.body.x>=-32 && b.body.x<=352 && b.body.y>=0 && b.time>0);
                }
                for(auto& d:g.d) frozen+=d.frozen;
                assert(held<=1 && active==frozen);
            }
        }
    }
    puts("PASS  72,000 randomized frames with ownership and bounds checks");
}
