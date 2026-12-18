#pragma once

namespace wii_snake {
constexpr unsigned maxLinks=18, poolSize=maxLinks+1;
enum class Phase : unsigned char { Idle, Move, Shake, Drop, Done };
struct Node {short x,y;};
struct Route {
    const Node* nodes;
    unsigned count,links,zone;
    float speed;
};
struct Block {
    float x,y;
    unsigned index,age;
    bool active,solid;
};
struct Train {
    const Route* route;
    Phase phase;
    unsigned step,ticks,elapsed;
    float travel;

    void start(const Route& path) {
        route=&path;step=ticks=elapsed=0;travel=0;phase=Phase::Idle;
    }
    void ride() {
        if(phase==Phase::Idle)phase=Phase::Move;
    }
    unsigned head() const {return step+route->links-1;}
    bool advance() {
        ++elapsed;
        if(phase==Phase::Move) {
            // daEnSnakeBlock_c 0x104680 and 0x104740. Both end guides
            // interpolate to the next cell and snap on its boundary.
            travel+=route->speed;
            if(travel<16)return false;
            travel=0;
            ++step;
            if(head()+1==route->count)phase=Phase::Shake;
            return true;
        }
        if(phase==Phase::Shake && ++ticks>=60) {
            phase=Phase::Drop;ticks=0;
        } else if(phase==Phase::Drop && ++ticks>8*route->links+160) {
            phase=Phase::Done;
        }
        return false;
    }
    float shake() const {
        return phase==Phase::Shake ? (ticks&2?-1.f:1.f) : 0;
    }
    static float drop(unsigned age) {
        // 0x1043c0 adds 3/16 per tick before moving, capped at four.
        unsigned accel=age<22?age:21;
        return (3.f/32)*accel*(accel+1)+4.f*(age-accel);
    }
    Block link(unsigned offset) const {
        // The inner links stay on the cell grid. A new link is made
        // at the front while the tail slides into the following cell.
        if(!route || phase==Phase::Done || offset>route->links ||
           (offset==route->links && !travel))return {};
        const unsigned index=step+offset;
        const auto& node=route->nodes[index];
        float x=node.x,y=node.y;
        if(travel && (offset==0 || offset==route->links)) {
            const auto& a=route->nodes[offset?index-1:index];
            const auto& b=route->nodes[offset?index:index+1];
            x=a.x+(b.x-a.x)*(travel/16);
            y=a.y+(b.y-a.y)*(travel/16);
        }
        bool solid=true;
        if(phase==Phase::Drop) {
            // The castle's upper nybble selects Collapse2 (0x105f00).
            unsigned delay=8*(route->links-1-offset);
            if(ticks>=delay) {
                y+=drop(ticks-delay+1);
                solid=false;
            }
        }
        unsigned age=offset<route->links?
            (route->links-1-offset)*unsigned(16.f/route->speed)+unsigned(travel/route->speed):0;
        return {x,y,index,age,true,solid};
    }
};
} // namespace wii_snake
