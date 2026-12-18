#include <cassert>
#include "../course/secrets/SurfaceRuns.hpp"
int main() {
    using namespace surface_runs;
    for(unsigned cell=0;cell<2048;++cell){
        if(cell/512!=1)assert(backdrop(cell)==cell);
        assert(backdrop(cell|0x8000)==backdrop(cell));
    }
    for(unsigned n=0; n<4; ++n){
        assert(source(328+n)==16+16*n);
        assert(source(332+n)==17+16*n);
        assert(backdrop(512+328+n)==512+16);
        assert(backdrop(512+332+n)==512+17);
        assert(backdrop(512+328+n)!=backdrop(512+332+n));
    }
    bool occupied[441]={};
    for(unsigned k=18; k<=23; ++k){
        assert(filler(k));
        assert(backdrop(512+k)==512+18);
        for(unsigned i=0;i<4;++i) {
            const unsigned cell=fade(k)+i;
            assert(cell<440 && !occupied[cell]);
            occupied[cell]=true;
            assert((cell>=304 && cell<308) || (cell>=336 && cell<348) ||
                   (cell>=353 && cell<357) || cell>=436);
        }
    }
    assert(!filler(17) && !filler(24));
    assert(backdrop(512+2)!=backdrop(512+18));
    assert(backdrop(512+34)!=backdrop(512+2));
}
