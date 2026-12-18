// c++ -std=c++17 -I ../../powerups/src contact_host.cpp -o check && ./check
#include <cassert>
#include <cstdio>
#include "DeckContact.hpp"
using namespace wii_rotor;

struct Room {
    float ceiling=150, floor=-50, right=500;
    ice::Tile tile(float x,float y) const {
        return y>=ceiling || y<=floor || x>=right?ice::Tile::Solid:ice::Tile::Air;
    }
};

struct ShotRoom : Room {
    int pops=0,captures=0;
    ice::Target bones{};
    bool water(const ice::Box&,float&) const {return false;}
    bool hostileLiquid(const ice::Box&) const {return false;}
    bool target(const ice::Box& box,ice::Target& out) const {
        if(!bones.id || !bones.body.touches(box))return false;
        out=bones;
        return true;
    }
    void splash(float,float) {}
    void pop(const ice::Box&) {++pops;}
    void burst(const ice::Box&) {}
    void defeat(const ice::Target&) {assert(false);}
    bool capture(int,const ice::Block&) {++captures;return true;}
};

struct Tower : ShotRoom {
    Segment before[4]{},after[4]{};
    bool solid=false;
    int shotContact(ice::Shot& shot,const ice::Player& p) const {
        ShotContact test{shot,p.body.x};
        if(solid)for(int i=0;i<4;++i)test.edge(before[i],after[i]);
        else test.deck(before[0],after[0]);
        return test.resolve();
    }
    void deck(Segment a,Segment b) {solid=false;before[0]=a;after[0]=b;}
    void box(float moveX,float moveY) {
        solid=true;
        before[0]={-8,16,8,16};
        before[1]={8,16,8,0};
        before[2]={8,0,-8,0};
        before[3]={-8,0,-8,16};
        for(int i=0;i<4;++i) {
            after[i]=before[i];
            after[i].translate(moveX,moveY);
        }
    }
};

static void shotTests() {
    using namespace ice;
    Tower w{};
    Player p{};
    auto near=[](float a,float b){return absval(a-b)<.001f;};
    // A wide t346 nearing its left turning point. The hand opens while
    // facing uphill. Mirror the shot so both directions are exercised.
    for(int sign=-1;sign<=1;sign+=2) {
        Sim sim{};
        p.body={-sign*14.f,-28.f/3,6,21};
        assert(p.fromHand(-sign*1.f,3.8f,sign));
        assert(sim.fire(p));
        Shot& s=sim.shots[0];
        Shot original=s;
        ShotRoom tiles{};
        tiles.bones=w.bones={1,Kind::Walk,{sign*16.f,32.f/3,6,16}};
        Segment tilted={-41.6025f,-sign*27.735f,41.6025f,sign*27.735f};
        auto next=tilted;
        next.translate(sign*.3f,.2f);
        w.deck(tilted,next);
        sim.stepShot(w,s,p);
        assert(s.bounced && s.dy==3.7f && s.life==124 && near(s.body.y,1.73333f));
        w.deck(next,next);
        for(int i=0;i<5 && s.life;++i)sim.stepShot(w,s,p);
        assert(!s.life && sim.blocks[0].active() && sim.blocks[0].enemy.id==1);
        Sim stock{};
        for(int i=0;i<5;++i)stock.stepShot(tiles,original,p);
        assert(!original.bounced && original.body.y< -15 && tiles.captures==0);
    }
    assert(w.captures==2 && w.pops==0);
    w.bones={};
    Sim sim{};
    const Segment level{-34,0,34,0};
    w.deck(level,level);
    auto step=[&](float x,float y,float dx,float dy,int life=100,bool bounced=false){
        Shot s{{x,y,3,6},dx,dy,life,bounced,false,dx<0?-1:1};
        sim.stepShot(w,s,p);
        return s;
    };
    assert(step(0,-7,3.6f,-3,125).bounced);             // hand correction
    assert(!step(0,-13,3.6f,-3,125).bounced);           // outside release range
    assert(!step(0,-6,3.6f,-3).bounced);                // descending from below
    assert(step(0,-2,1.5f,3.7f,80,true).life==79);       // no underside
    assert(!step(32,1,3.6f,-3).bounced);                 // center clears the edge
    assert(!step(0,2,-1.5f,-3,80,true).life);           // second contact pops
    assert(w.pops==1);
    w.deck(level,{-35,2,33,2});
    assert(step(0,4,-3.6f,-3).body.y==2);               // rising deck
    w.deck(level,{-35,-3,33,-3});
    assert(!step(0,4,-3.6f,-3).bounced);                // lowering deck
    w.box(0,1);
    auto fromAbove=step(0,19,3.6f,-3);
    assert(fromAbove.bounced && fromAbove.body.y==17);
    assert(!step(1,19,-1.5f,-3,80,true).life);
    assert(!step(-12,4,3.6f,-3).life && !step(12,4,-3.6f,-3).life);
    assert(!step(0,-7,1.5f,3.7f,80,true).life);
    assert(step(12,-7,1.5f,3.7f,80,true).life==79);
    p.body.x=-17;
    assert(!step(-3,6,3.6f,-3,125).life);              // glove across a face
    w.box(-3,0);
    assert(!step(-15,5,1.5f,-1,80,true).life);         // box moves into the shot
    w.box(3,0);
    assert(step(-12,5,1.5f,-1,80,true).life==79);       // box moving away
    w.box(0,0);
    for(auto& e:w.after) {
        auto rotate=[](float& x,float& y) {
            const float u=.8f*x-.6f*y;
            y=.6f*x+.8f*y;
            x=u;
        };
        rotate(e.ax,e.ay);
        rotate(e.bx,e.by);
    }
    for(int i=0;i<4;++i)w.before[i]=w.after[i];
    auto slope=step(-6,16.1f,-3.6f,-3);
    assert(slope.bounced && near(slope.body.y,12.8f));
    assert(!step(8,5,-3.6f,-3).life);
    std::puts("Tower ice ball contacts passed");
}

int main() {
    shotTests();
    Room room;
    const Segment level{-34,0,34,0};
    const Segment moved{-31,2,37,2};
    const Segment tilt{-30,-5,30,5};
    ice::Block cube{};
    auto support=[&](const Segment& prev,const Segment& now,float fall) {
        Contact floor{};
        floor.test(prev,now,cube,fall);
        return floor.resolve(room,cube);
    };
    auto near=[](float a,float b){return ice::absval(a-b)<.001f;};
    cube.body={0,0,8,22};
    cube.phase=ice::Phase::Rest;
    assert(support(level,moved,-.1875f)==1);
    assert(cube.body.x==3 && cube.body.y==2 && cube.phase==ice::Phase::Rest);
    assert(support(moved,level,-.1875f)==1 && cube.body.x==0 && cube.body.y==0);
    // The radius is inset by half a pixel at the contact sample.
    cube.body={0,1.25f,8,22};
    assert(support(tilt,tilt,-.1875f)==1 && near(cube.body.y,1.25f));
    // Follow an actual one-frame update of a narrow swinging deck.
    Segment old{-33.686f,-4.589f,33.686f,4.589f};
    Segment now{-33.671f,-4.705f,33.671f,4.705f};
    old.translate(764.05f,-1542.1f);
    now.translate(764.78f,-1541.98f);
    room.right=16384;
    room.floor=-8192;
    float foot,along;
    assert(old.floor(764,7.5f,foot,along));
    cube.body={764,foot,8,22};
    assert(support(old,now,-.1875f)==1 && cube.body.x>764.7f && cube.body.y>foot);
    cube.body={0,-4,8,22};
    cube.phase=ice::Phase::Falling;
    assert(support(level,moved,-2)==0);
    cube.body.y=5;
    assert(support(level,moved,-2)==0);
    assert(support(level,moved,-4)==1 && cube.body.x==0 && cube.body.y==2);
    cube.phase=ice::Phase::Sliding;
    cube.dx=6;
    cube.body={38,0,8,22};
    assert(support(level,level,-.1875f)==1);
    cube.body.x+=cube.dx;
    assert(support(level,level,-.1875f)==0 && cube.dx==6);
    cube.phase=ice::Phase::Rest;
    cube.body={0,3,8,22};
    cube.time=ice::lifetime;
    assert(support(level,level,-.1875f)==1 && cube.body.y==0);
    room.ceiling=23;
    assert(support(level,moved,-.1875f)==-1);
    room={};
    cube.body={0,0,8,22};cube.crashOnFall=true;cube.dropHeight=25;
    assert(support(level,level,-1)==-1);
    assert(support(level,{0,44,7,44},-.1875f)==0);
    std::puts("Moving ice support passed");
}
