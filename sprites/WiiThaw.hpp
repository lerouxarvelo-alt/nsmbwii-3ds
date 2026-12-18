#pragma once

namespace wii_thaw {
constexpr unsigned frozenMouth=0x500, frozenCoin=0x501, activeMouth=0x502;
constexpr unsigned coin=15, attackFrames=10, capacity=147;
struct Cell {
    unsigned short x,depth;
    static Cell at(float x,float depth) {
        return {static_cast<unsigned short>(int(x)&~15),
                static_cast<unsigned short>(int(depth)&~15)};
    }
};
struct Fire {
    float x,depth,rx,ry,dx,dy;
};
struct Mouth {
    Cell cell;
    unsigned begin;
};
struct Field {
    Mouth mouths[capacity];
    unsigned count,frame;

    void clear() {count=frame=0;}

    template<typename World>
    bool thaw(World& world,Cell cell) {
        auto* tile=world.cell(cell);
        if(!tile)return false;
        const auto raw=*tile&0x7ff;
        if(raw==frozenMouth && count<capacity) {
            mouths[count++]={cell,frame};
            *tile=activeMouth;
        } else if(raw==frozenCoin) {
            *tile=coin;
        } else return false;
        world.steam(cell,raw);
        return true;
    }

    template<typename World>
    bool strike(World& world,Fire fire) {
        // Check both ends of a native projectile's frame. Probe the
        // leading corner first so a glancing hit thaws just one tile.
        const float xside=fire.dx<0 ? -fire.rx : fire.rx;
        const float yside=fire.dy<0 ? -fire.ry : fire.ry;
        for(int step=0;step<2;++step) {
            const float x=fire.x+step*fire.dx, y=fire.depth+step*fire.dy;
            for(unsigned corner=0;corner<4;++corner) {
                const auto test=Cell::at(x+((corner&1)?-xside:xside),
                                         y+((corner&2)?-yside:yside));
                if(thaw(world,test))return true;
            }
        }
        return false;
    }

    template<typename World>
    void animate(World& world) {
        ++frame;
        for(unsigned i=0;i<count;++i) {
            auto& mouth=mouths[i];
            if(!world.near(mouth.cell))continue;
            auto* tile=world.cell(mouth.cell);
            if(!tile || *tile<activeMouth || *tile>=activeMouth+attackFrames)continue;
            *tile=activeMouth+(frame-mouth.begin)%attackFrames;
        }
    }
};
}
