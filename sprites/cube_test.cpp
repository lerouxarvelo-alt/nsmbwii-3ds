#include "WiiCube.hpp"
#include <cassert>
#include <cstdio>

using namespace ice;
using namespace wii_cube;

struct Field {
    unsigned short cells[8][16]{};
    int broken{},victims{},lost{};
    unsigned short* cell(Cell p) {
        if(p.x<0 || p.x>=256 || p.depth<0 || p.depth>=128)return nullptr;
        return &cells[p.depth/16][p.x/16];
    }
    Tile tile(float x,float y) {
        auto* ptr=cell(Cell::at(x,y));
        return (y<=-96 || (ptr && *ptr==unit))?Tile::Solid:Tile::Air;
    }
    void crack(Box) {++broken;}
    bool hostileLiquid(const Box&)const{return false;}
    bool water(const Box&,float&)const{return false;}
    bool live(int,const Block& b)const{return placed(b);}
    void splash(float,float){}
    void burst(Box){}
    void pop(Box){}
    bool target(Box test,Target& out)const{
        out={77,Kind::Walk,{151,-96,7,14}};
        return !victims && out.body.touches(test);
    }
    void sync(int,const Block&){}
    void release(int,const Block&,End) {++lost;}
    void defeat(Target t) {assert(t.id==77);++victims;}
    bool capture(int,const Block&){return false;}
};

int main(){
    assert(relevant(0x304) && relevant(0x514) && relevant(0x905) && !relevant(0));
    Field field;
    Sim sim{};
    Pile pile{};
    Player p{};
    p.body={66,-96,6,28};
    p.facing=1;
    p.canGrab=p.hold=p.shoot=true;
    field.cells[5][4]=unit;
    p.canGrab=false;
    pile.touch(field,sim,p,false,false);
    assert(field.cells[5][4]==unit);
    p.canGrab=true;
    // Adjacent with the right edge 2 px into the tested cell.
    p.body.x=58;
    pile.touch(field,sim,p,false,false);
    assert(!p.shoot && field.cells[5][4]==0);
    sim.tick(field,p);
    assert(sim.carrying() && placed(sim.blocks[0]));
    for(int i=0;i<48;i++)sim.tick(field,p);
    assert(sim.blocks[0].body.y>=-70);
    p.hold=false;
    for(int i=0;i<32;i++)sim.tick(field,p);
    assert(!sim.carrying() && field.victims==1);
    sim.clear(field);
    assert(!sim.busy());
    field.cells[5][3]=field.cells[4][3]=field.cells[3][3]=unit;
    assert(pile.smash(field,{48,80}) && field.broken==1);
    assert(field.cells[5][3]==unit && field.cells[4][3]==unit && field.cells[3][3]==0);
    field.cells[3][3]=0x123;
    assert(!pile.smash(field,{48,48}) && field.cells[3][3]==0x123);
    for(auto& b:sim.blocks)b.phase=Phase::Anchor;
    p.hold=true;
    p.body.x=42;
    pile.touch(field,sim,p,false,false);
    assert(field.cells[4][3]==unit && field.cells[5][3]==unit);
    p.pound=true;
    p.body={56,-64,6,28};
    pile.touch(field,sim,p,false,false);
    assert(!field.cells[4][3] && field.cells[5][3]==unit && field.broken==2);
    std::puts("Ice cubes: lift, throw, strike, cleanup, stack, slot exhaustion, pound passed.");
}
