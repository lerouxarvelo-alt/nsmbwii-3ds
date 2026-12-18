#include "WiiPalm.hpp"
#include "WiiPokey.hpp"
#include <cassert>

int main() {
    using namespace wii_pokey;
    for(unsigned i=0;i<8;++i) {
        assert(size(i)==i+2);
        assert(marked(tag|i,room));
        assert(!marked(tag|i,room+1) && !marked(tag|8u,room));
    }
    assert(speed(9)==.03125f && speed(2)==.4375f && speed(4)==.3125f);
    Beat beat{};
    assert(beat.advance(true));
    for(unsigned i=0;i<13;++i) {assert(!beat.fruit);assert(!beat.advance(false));}
    assert(beat.fruit && beat.age==14);
    for(unsigned i=0;i<86;++i)assert(!beat.advance(i==12));
    assert(beat.left==1 && beat.advance(false));
    for(unsigned i=0;i<13;++i) {assert(beat.fruit);assert(!beat.advance(false));}
    assert(!beat.fruit);
    assert(wii_palms::drop(17)==1 && wii_palms::drop(-27)==11 && wii_palms::drop(-4)==0);
    assert(wii_palms::relevant(0x205) && !wii_palms::relevant(0x305));
    wii_palms::Motion palm{};
    assert(palm.advance(true,false) && palm.frame==60);
    for(unsigned i=0;i<46;++i)assert(!palm.advance(true,false));
    assert(palm.frame==106 && !palm.advance(true,false) && !palm.frame);
    assert(palm.advance(true,true) && palm.frame==107 && !palm.advance(true,true));
    for(unsigned i=0;i<46;++i)assert(!palm.advance(false,false));
    assert(!palm.frame);
}
