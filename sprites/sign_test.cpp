// Private build test. A missing directional sign or a second tile offset
// should be caught even when the camera never reaches the sky platforms.
#include <cassert>
#include <iostream>
#include "WiiSign.hpp"
#include "WiiSignData.hpp"

int main(){
    using namespace wii_sign;
    assert(sizeof(art)/sizeof(*art)==8);
    for(const auto& a:art)assert(a.count==107 && a.bytes>=0x4b80+36u*a.count);
    unsigned signs=0,rooms=0,peak=0,inRoom=0,sky=0;
    const Site* last=nullptr;
    for(const auto& s:sites) {
        assert(!(s.data&~0x17) && s.pose()<8);
        assert(s.rootY()==-float(s.bottom));
        assert(s.visible(float(s.x),s.rootY(),320,192));
        assert(s.visible(s.x-240.f,s.rootY(),480,288));
        assert(!s.visible(s.x-266.f,s.rootY(),480,288));
        if(!last || last->level!=s.level || last->area!=s.area || last->zone!=s.zone){
            ++rooms;
            inRoom=0;
        }
        if(++inRoom>peak)peak=inRoom;
        last=&s;
        if(s.level==0x0101) {
            // Check against the top of the original course tiles, not the
            // derived actor coordinates. First three stand on turf, last
            // four stand on the one-way orange decks.
            switch(s.x){
                case 840:assert(s.rootY()==-38*16 && s.pose()==0);break;
                case 3448:assert(s.rootY()==-35*16 && s.pose()==2);break;
                case 3680:assert(s.rootY()==-31*16 && s.pose()==1);break;
                case 4544:assert(s.rootY()==-23*16 && s.pose()==0);++sky;break;
                case 5024:assert(s.rootY()==-25*16 && s.pose()==1);++sky;break;
                case 5536:case 5912:assert(s.rootY()==-21*16 && s.pose()==0);++sky;break;
                default:assert(false);
            }
            assert(s.area==0 && s.zone==0);
            ++signs;
        }
    }
    assert(signs==7 && sky==4);
    assert(peak==maxSigns);
    std::cout<<"Grounded 1-1 signs: "<<signs<<" (decks: "<<sky<<"); "
             <<sizeof(sites)/sizeof(*sites)<<" directional signs in "<<rooms<<" rooms\n";
}
