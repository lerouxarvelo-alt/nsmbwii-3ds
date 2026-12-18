#include "WiiBubble.hpp"
#include <cassert>

int main() {
    using namespace wii_bubbles;
    for(int k=0;k<3;++k) {
        Ball b{784,320,(unsigned char)k,3,k==2,true};
        Motion m{};
        m.start(b);
        Region region{};
        region.place(b,m);
        float surface=0;
        assert(region.contains(784,-320,&surface));
        assert(surface==-320+b.height()*.5f);
        const float top=surface;
        assert(region.nearSurface(784,top-18,surface));
        assert(region.nearSurface(784,top+4,surface));
        assert(surface==top);
        assert(!region.nearSurface(784,top+5,surface));
        assert(!region.nearSurface(784,top-19,surface));
        assert(!region.nearSurface(784,-320,surface));
        assert(!region.nearSurface(784+region.rx+1,top,surface));
        assert(region.nearSurface(784+region.rx*.6f,-320+region.ry*.8f-4,surface));
        assert(__builtin_fabsf(surface-(-320+region.ry*.8f))<.001f);
        assert(region.contains(784+b.width()*.5f,-320,nullptr));
        assert(!region.contains(784+b.width()*.5f,-321,nullptr));
        assert(!region.contains(784,-320-b.height()*.5f-1,nullptr));
        assert(!region.contains(784,-320+b.height()*.5f+1,nullptr));
        m.advance(b);
        assert(m.shift==-.5f);
        bool low=false,high=false;
        for(int frame=0;frame<640;++frame) {
            const float before=m.shift;
            m.advance(b);
            assert(m.shift>=-48 && m.shift<=48);
            assert(__builtin_fabsf(m.shift-before)<=.5001f);
            low|=m.shift==-48;
            high|=m.shift==48;
            region.place(b,m);
            assert(region.x==784+(k==2?m.shift:0));
            assert(region.y==-320+(k==2?0:m.shift));
        }
        assert(low && high);
    }
}
