#include "WiiGeyser.hpp"
#include <cassert>
#include <cstdio>

int main() {
    using namespace wii_geyser;
    Pulse pulse{};
    int spans[5]{}, cycles=0;
    float maximum=0;
    for(int t=0;t<2000;++t) {
        auto old=pulse.stage;
        ++spans[unsigned(old)];
        pulse.advance();
        if(pulse.scale>maximum)maximum=pulse.scale;
        assert(pulse.height()>=0 && pulse.height()<1.2f);
        if(pulse.stage==Stage::Sign || pulse.stage==Stage::Rest)assert(!pulse.solid());
        if(pulse.stage==Stage::Fade && pulse.age>=80)assert(!pulse.solid());
        if(old==Stage::Rest && pulse.stage==Stage::Sign) {
            ++cycles;
            break;
        }
    }
    std::printf("Geysers: sign %d, rise %d, surge %d, fade %d, rest %d, peak %.4f\n",
                spans[0],spans[1],spans[2],spans[3],spans[4],maximum);
    assert(cycles==1 && spans[0]==60 && spans[1]>56);
    assert(spans[2]>120 && spans[3]==100 && spans[4]==90);
    assert(maximum>peak && relevant(0x414) && !relevant(0));
}
