#pragma once
#include "IceCore.hpp"

// Continuous contact with a one-way rail. All positions are in stage units.
// No pointer or actor ID is carried between frames. The floor disappears as
// soon as its owner stops participating in collision.
namespace wii_cargo {
struct Deck {
    float x,y,previousX,previousY,half;
};
struct Contact {
    float x,y;
    bool found;

    void test(const Deck& d,const ice::Block& b,float drop) {
        using namespace ice;
        const float dx=d.x-d.previousX, dy=d.y-d.previousY;
        if(!(d.half>0 && d.half<=256 && absval(dx)<=12 && absval(dy)<=12))return;
        const float gap=b.body.y-d.previousY;
        // A newly captured enemy may rest a few pixels above the deck
        // because its hurt box deliberately omits the soles of its feet.
        const bool fresh=b.phase==Phase::Rest && b.time>=lifetime-1;
        const bool standing=(b.phase==Phase::Rest || b.phase==Phase::Sliding) &&
            b.dy==0 && absval(gap)<=(fresh?3.25f:0.75f);
        if(!standing && (gap<-.25f || b.body.y+drop>d.y))return;
        const float before=b.body.x-d.previousX;
        const float after=b.body.x+(standing?dx:0)-d.x;
        if(absval(after)>=d.half+b.body.r-.5f ||
           (standing && absval(before)>=d.half+b.body.r-.5f))return;
        if(found && y>=d.y)return;
        found=true;
        x=b.body.x+(standing?dx:0);
        y=d.y;
    }

    template<class World> int resolve(World& w,ice::Block& b) const {
        if(!found)return 0;
        using namespace ice;
        const float dx=x-b.body.x,dy=y-b.body.y;
        // A sliding block can land on a lift, slide off the end, then
        // keep its horizontal velocity through the fall. A wall stops
        // sideways carry. A ceiling can crush a rising block.
        if(dx && !Sim::wall(w,b.body,dx))b.body.x=x;
        if(dy>0 && Sim::ceiling(w,b.body,dy) && !Sim::ceiling(w,b.body,0))return -1;
        if(dy<0 && Sim::floorAt(w,b.body,dy))return 0;
        b.body.y=y;
        b.dy=0;
        if(b.crashOnFall && b.dropHeight-y>=23.5f)return -1;
        b.crashOnFall=false;
        if(b.phase!=Phase::Sliding)b.phase=Phase::Rest;
        return 1;
    }
};
}
