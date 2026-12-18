#include "../sprites/WiiCargo.hpp"
#include <cassert>
using namespace ice;
using namespace wii_cargo;
struct World {
    Deck deck{};
    bool wall=false,roof=false;
    Tile tile(float x,float y) {
        return (wall && x>8) || (roof && y>18) || y<-128 ? Tile::Solid : Tile::Air;
    }
    int support(Block& b,float dy) {
        Contact c{};
        c.test(deck,b,dy);
        return c.resolve(*this,b);
    }
};
int main(){
    World w{};
    Block b{};b.body={0,0,8,16};b.time=lifetime;b.phase=Phase::Rest;
    for(int i=0;i<900;i++) {
        auto d= i%60 <30?1.f:-1.f;
        w.deck={w.deck.x+d*1.75f,w.deck.y+d*.5f,w.deck.x,w.deck.y,104};
        assert(!Sim::drop(w,b) && b.phase==Phase::Rest);
        assert(b.body.x==w.deck.x && b.body.y==w.deck.y && b.dy==0);
    }
    w.deck={0,0,0,0,104};
    b.phase=Phase::Falling;b.dy=-3;b.body.y=2.5f;
    assert(!Sim::drop(w,b) && b.phase==Phase::Rest && b.body.y==0);
    b.phase=Phase::Sliding;b.dx=4;
    assert(!Sim::drop(w,b) && b.phase==Phase::Sliding && b.dx==4);
    b.body.x=113;
    assert(!Sim::drop(w,b) && b.dy<0 && b.body.y<0);
    b.phase=Phase::Falling;b.body.x=0;b.body.y=-1;
    assert(!Sim::drop(w,b) && b.phase==Phase::Falling && b.body.y<-1);
    b.body.y=1;b.crashOnFall=true;b.dropHeight=24;
    assert(Sim::drop(w,b));
    b={};b.body={0,0,8,16};b.phase=Phase::Rest;
    w.wall=true; w.deck={2,1,0,0,80};
    assert(!Sim::drop(w,b) && b.body.x==0 && b.body.y==1);
    w.roof=true;w.deck={2,3,2,1,80};
    assert(Sim::drop(w,b));
    w.roof=false;w.deck={0,81,2,1,80};
    assert(!Sim::drop(w,b) && b.phase==Phase::Falling);
    // A stale contact cannot drag a block across a room transition.
    assert(b.body.x==0 && b.body.y<1);
}
