#pragma once
#include "WiiCube.hpp"
namespace wii_pow {
constexpr unsigned short unit=0x37a;
constexpr unsigned coinTag=0x57504330;
constexpr int handle=-0x504f5700;
struct Pulse {short scale, lift;};
struct Place {
    unsigned short level;
    unsigned char area,zone;
    short x,y;
    wii_cube::Cell cell()const{return {(x+7)&~15,(y+7)&~15};}
};
inline bool lifted(const ice::Block& b) {
    return b.enemy.id>=handle && b.enemy.id<handle+ice::maxBlocks;
}
struct Impact {
    float x,y;
    unsigned age;
    void start(const ice::Box& b){x=b.x;y=b.y;age=1;}
};
struct Drop {
    unsigned id;
    float speed;
    unsigned frames;
    void start(unsigned key) {
        id=key;speed=0;frames=150;
    }
    template<class World> bool step(World& w,float x,float& center) {
        if(!frames)return false;
        --frames;
        speed=ice::minf(5.25f,speed+.24f);
        ice::Box test{x,center-14,12,28};
        for(float rest=speed;rest>0;rest-=1) {
            const float step=ice::minf(1,rest);
            if(ice::Sim::floorAt(w,test,-step)) {
                frames=0;
                break;
            }
            test.y-=step;
        }
        center=test.y+14;
        return true;
    }
};
template<class World> bool grab(World& w,ice::Sim& sim,ice::Player& p,wii_cube::Cell cell) {
    if(!p.hold || !p.canGrab || p.pound || sim.motion.active || sim.carrying() || sim.wantsGrab(p))return false;
    auto* ptr=w.cell(cell);
    if(!ptr || (*ptr&0x7ff)!=unit)return false;
    ice::Block block{};
    block.phase=ice::Phase::Rest;
    block.body=cell.box();
    block.time=ice::lifetime;
    if(!ice::Sim::canPick(block,p))return false;
    for(int i=0;i<ice::maxBlocks;++i) {
        if(sim.blocks[i].active())continue;
        block.enemy={handle+i,ice::Kind::Walk,block.body};
        sim.blocks[i]=block;
        *ptr=0;
        p.shoot=false;
        return true;
    }
    return false;
}
}
