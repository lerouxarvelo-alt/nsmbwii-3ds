#pragma once
#include "../src/IceCore.hpp"

// Standalone test range. The player and targets are fixtures, not emulated actors.
namespace range {
using namespace ice;
struct Dummy { Target t; bool frozen, gone; };
struct Range {
    Sim s;
    Player p;
    float vy, vx;
    bool grounded;
    int level, frame, count, smashed, thawed, defeats, grabbed, fired, captures, thrown;
    Dummy d[6];
    int burstIndex;
    struct Flash { float x,y; int start; } flashes[8];

    void add(float x,float y,Kind kind) {
        d[count]={{count+1,kind,{x,y,7,13}},false,false};
        count++;
    }
    void init(int stage) {
        *this={};
        p={{26,0,6,21},1,false,false,false,true};
        grounded=true; level=stage;
        if(stage==0) { add(66,0,Kind::Walk); add(162,0,Kind::Walk); add(227,0,Kind::Walk); }
        if(stage==1) { add(91,19,Kind::Fly); add(180,0,Kind::Walk); add(242,39,Kind::Fly); }
        if(stage==2) { add(87,14,Kind::Swim); add(165,23,Kind::Swim); add(242,13,Kind::Swim); }
    }
    Tile tile(float x,float y) const { return x<0 || x>=320 || y<0 ? Tile::Solid : Tile::Air; }
    bool hostileLiquid(const Box&) const {return false;}
    bool water(const Box&,float& y) const { y=39; return level==2; }
    bool target(const Box& b,Target& out) {
        for(const auto& f:d) if(f.t.id && !f.gone && !f.frozen && f.t.body.touches(b)) {out=f.t; return true;}
        return false;
    }
    bool capture(int,const Block& b) { d[b.enemy.id-1].frozen=true; ++captures; return true; }
    bool live(int,const Block& b) { return !d[b.enemy.id-1].gone; }
    void sync(int,const Block& b) {
        Dummy& obj=d[b.enemy.id-1];
        obj.t.body.x=b.body.x; obj.t.body.y=b.body.y;
    }
    void release(int,const Block& b,End why) {
        Dummy& obj=d[b.enemy.id-1];
        obj.frozen=false;
        if(why==End::Thaw) ++thawed;
        else { obj.gone=true; if(why==End::Smash) { ++smashed; burst(b.body); } }
    }
    void defeat(const Target& t) { d[t.id-1].gone=true; ++defeats; burst(t.body); }
    void burst(const Box& b) { flashes[(burstIndex++)%8]={b.x,b.y+b.h*.5f,frame}; }
    void pop(const Box& b) {burst(b);}
    void splash(float x,float y) {burst({x,y,1,0});}
    enum Input : int { Left=1, Right=2, Jump=4, Shoot=8, Grab=16, Pound=32 };
    void run(int held,int pressed) {
        ++frame;
        if(held&(Left|Right)) p.facing=(held&Right)?1:-1;
        vx=((held&Right)?1.65f:0)-((held&Left)?1.65f:0);
        if(s.motion.locked())vx=0;
        if((pressed&Jump) && grounded && !s.motion.locked()) { vy=4.75f; grounded=false; }
        if((pressed&Pound) && !grounded && !s.carrying()) { p.pound=true; vy=-5; }
        if(p.pound) vx=0;
        Box& a=p.body;
        float nx=minf(320-a.r,maxf(a.r,a.x+vx));
        for(const auto& b:s.blocks) if(b.solid() && a.y<b.body.top()-.01f && a.top()>b.body.y) {
            float dist=b.body.r+a.r;
            if(a.x<=b.body.x-dist && nx>b.body.x-dist) nx=b.body.x-dist;
            if(a.x>=b.body.x+dist && nx<b.body.x+dist) nx=b.body.x+dist;
        }
        a.x=nx;
        float floor=0;
        for(const auto& b:s.blocks) if(b.solid() && absval(a.x-b.body.x)<a.r+b.body.r &&
             a.y>=b.body.top()-1.3f && vy<=0) floor=maxf(floor,b.body.top());
        vy=maxf(vy-.215f,-5.5f);
        a.y+=vy;
        grounded=a.y<=floor;
        if(grounded) { a.y=floor; vy=0; }
        p.hold=(held&Grab)!=0; p.shoot=(pressed&Shoot)!=0;
        p.vx=vx; p.vy=vy; p.air=!grounded; p.swim=level==2 && a.y+10<39; p.swimming=p.swim && !grounded;
        bool was=s.carrying();
        int old=s.delay;
        s.tick(*this,p);
        if(s.delay>old) ++fired;
        if(s.carrying() && !was) ++grabbed;
        if(!s.carrying() && was && !p.hold) ++thrown;
        if(grounded) p.pound=false;
    }
};
} // namespace range
