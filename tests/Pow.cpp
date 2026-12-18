#include "../sprites/WiiPow.hpp"
#include <cassert>
using namespace ice;

struct Tiles {
    unsigned short block=wii_pow::unit;
    unsigned short* cell(wii_cube::Cell c) {return c.x==4960 && c.depth==1168?&block:nullptr;}
    Tile tile(float,float y) {return y<-1184?Tile::Solid:Tile::Air;}
};
int main() {
    wii_pow::Place place{0x0102,1,1,4960,1168};
    auto c=place.cell();
    assert(c.x==4960 && c.depth==1168);
    const auto box=c.box();
    assert(box.x==4968 && box.y==-1184);
    Sim sim{}; Tiles w;
    Player p{{4952,-1184,6,28},1,true,false,false,true};
    assert(!wii_pow::grab(w,sim,p,c));
    p.hold=true;
    p.pound=true;
    assert(!wii_pow::grab(w,sim,p,c));
    p.pound=false;p.canGrab=false;
    assert(!wii_pow::grab(w,sim,p,c));
    p.canGrab=true;p.body.y=-1168;
    assert(!wii_pow::grab(w,sim,p,c));
    p.body.y=-1184;
    sim.motion.active=true;
    assert(!wii_pow::grab(w,sim,p,c));
    sim.motion.active=false;
    for(auto& b:sim.blocks)b.phase=Phase::Sinking;
    assert(!wii_pow::grab(w,sim,p,c) && p.shoot && w.block==wii_pow::unit);
    sim.blocks[3]={};
    assert(wii_pow::grab(w,sim,p,c));
    assert(!p.shoot && !w.block && sim.wantsGrab(p) && !sim.carrying());
    assert(!wii_pow::grab(w,sim,p,c));
    assert(wii_pow::lifted(sim.blocks[3]) && !wii_cube::placed(sim.blocks[3]));
    assert(!wii_pow::lifted(sim.blocks[0]));
    wii_pow::Drop d{};
    float y=-976;
    assert(!d.step(w,4800,y) && y==-976);
    d.start(9);
    for(int i=0;i<150 && d.frames;++i) {
        float last=y;
        assert(d.step(w,4800,y) && y<=last && y>=-1170 && last-y<=5.26f);
    }
    assert(!d.frames && y<-1169 && y>=-1170 && !d.step(w,4800,y));
    d.start(10);
    assert(d.id==10 && d.frames==150 && d.speed==0);
}
