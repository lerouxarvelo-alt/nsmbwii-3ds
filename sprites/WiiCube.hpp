#pragma once
#include "IceCore.hpp"

// Placed 16×16 ice cubes stay in layer 1 while at rest. They only take a
// simulation slot when lifted, so even a wall of 15 cubes is fully solid.
namespace wii_cube {
constexpr unsigned short unit = 0x377;  // slot 1, tile 375 in tilepacks.py
constexpr int idBase = -0x43554200;
inline bool placed(const ice::Block& b) {
    return b.enemy.id>=idBase && b.enemy.id<idBase+ice::maxBlocks;
}
inline bool relevant(unsigned key) {
    return key==0x304 || key==0x305 || key==0x514 || key==0x601 || key==0x905;
}

struct Cell {
    int x,depth;  // top-left, 16-pixel grid, y positive downward
    ice::Box box() const {return {float(x+8),float(-depth-16),8,16};}
    Cell above()const{return {x,depth-16};}
    static Cell at(float x,float y) {
        return {int(x)&~15,int(-y)&~15};
    }
};

template<class World>
bool remove(World& world,Cell c) {
    // Never write through the shared page for an unallocated map cell.
    auto* tile=world.cell(c);
    if(!tile || (*tile&0x7ff)!=unit)return false;
    *tile=0;
    return true;
}

struct Pile {
    Cell hole;
    unsigned wait;
    template<class World>
    void settle(World& world) {
        if(!wait || --wait)return;
        Cell below=hole;
        for(int j=0;j<16;++j) {
            auto* dst=world.cell(below);
            if(!dst || *dst || !remove(world,below.above()))break;
            *dst=unit;
            below=below.above();
        }
    }
    template<class World>
    bool smash(World& world,Cell c) {
        if(!remove(world,c))return false;
        world.crack(c.box());
        hole=c;wait=1;
        settle(world);
        return true;
    }
    template<class World>
    bool shoot(World& world,const ice::Block& block) {
        if(block.phase!=ice::Phase::Sliding)return false;
        const auto& b=block.body;
        const float edge=b.x+(block.dx>0?1:-1)*(b.r+ice::absval(block.dx));
        return smash(world,Cell::at(edge,b.y+3)) || smash(world,Cell::at(edge,b.top()-3));
    }
    template<class World>
    bool pickup(World& world,ice::Sim& sim,ice::Player& p,Cell c) {
        ice::Block b{};
        b.phase=ice::Phase::Rest;
        b.body=c.box();
        b.time=ice::lifetime;
        if(!ice::Sim::canPick(b,p) || !remove(world,c))return false;
        for(int i=0;i<ice::maxBlocks;++i) {
            if(sim.blocks[i].active())continue;
            b.enemy={idBase+i,ice::Kind::Walk,b.body};
            sim.blocks[i]=b;
            p.shoot=false;
            hole=c;wait=18;
            return true;
        }
        // No free slot. Undo the reservation instead of losing the tile.
        *world.cell(c)=unit;
        return false;
    }
    template<class World>
    void touch(World& world,ice::Sim& sim,ice::Player& p,bool head,bool fast) {
        settle(world);
        const auto& body=p.body;
        const float x=body.x;
        if(p.pound || p.invincible) {
            if(smash(world,Cell::at(x,body.y-2)))return;
        }
        if(head && smash(world,Cell::at(x,body.top()+3)))return;
        const float side=x+p.facing*(body.r+2.f);
        if(fast || p.invincible) {
            smash(world,Cell::at(side,body.y+6));
            return;
        }
        if(!p.hold || !p.canGrab || p.pound || sim.motion.active ||
           sim.carrying() || sim.wantsGrab(p))return;
        // Prefer the upper reachable cell if a column touches the player.
        if(body.h>16 && pickup(world,sim,p,Cell::at(side,body.top()-1)))return;
        pickup(world,sim,p,Cell::at(side,body.y+4));
    }
};
}
