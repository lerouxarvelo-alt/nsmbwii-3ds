// Build this after generating the user's private WiiCrystalData.hpp.
#include "WiiCrystal.hpp"
#include "WiiCrystalData.hpp"
#include "WiiCrystalCoin.hpp"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>

using namespace wii_crystals;
constexpr double unit = 3.141592653589793 / 32768;

static void compare(const Site& site) {
    assert(site.amplitude() == 2048 && site.dwell() == 16);
    assert(std::abs(site.step()) == 96);
    Phase phase{};
    unsigned angle=0, hold=0, crossings=0;
    int previous=0;
    for (unsigned frame=0;frame<1500;++frame) {
        const unsigned next = hold ? angle : (angle+site.step()) & 65535u;
        // Gold computes its new 32-bit angle first. Compare the published
        // 16 bits against the original Wii sample from the start of the step.
        const auto raw=0xc0000000u+int(std::sin(next*unit)*site.amplitude()*65536);
        phase.publish(raw,hold!=0);
        int expected=hold?previous:int(std::floor(std::sin(angle*unit)*site.amplitude()));
        assert(std::abs(phase.turn()-expected)<=1);
        previous=expected;
        if(hold) --hold;
        else if ((angle>>14)!=(next>>14) && ((next>>14)&1)==(site.step()>0)) {
            hold=site.dwell();
            ++crossings;
        }
        angle=next;

        Pose pose{};
        pose.set(site,phase.turn());
        const double a=phase.turn()*unit;
        const double x=site.centerX-site.pivotX,y=site.pivotY-site.centerY;
        assert(std::abs(pose.x-site.pivotX-(x*std::cos(a)-y*std::sin(a)))<.0006);
        assert(std::abs(pose.y+site.pivotY-(y*std::cos(a)+x*std::sin(a)))<.0006);
        assert(std::abs(pose.s*pose.s+pose.c*pose.c-1)<.00001f);
        float height=0, along=0;
        assert(pose.top(site,pose.x,8,height,along));
        float depth=0;
        assert(pose.contains(site,pose.x,pose.y,depth));
        assert(std::abs(depth-site.halfHeight)<.0001f);
        assert(!pose.contains(site,pose.x+site.halfWidth*2,pose.y,depth));

        Pose nextPose{};
        nextPose.set(site,phase.turn()+19);
        Landing resulting{};
        resulting.test(site,pose,nextPose,pose.x,height,8,0,-.1f,false);
        assert(resulting.found);
        float newFloor;
        assert(nextPose.top(site,resulting.x,8,newFloor,along));
        assert(std::abs(resulting.y-newFloor)<.0001);
        Landing below{};
        below.test(site,pose,nextPose,pose.x,height-9,8,0,-.1f,false);
        assert(!below.found);
        if(&site==&sites[ice.site]) {
            float px=site.pivotX+pose.c*(ice.x-site.pivotX)-pose.s*(site.pivotY-ice.y);
            float py=-float(site.pivotY)+pose.s*(ice.x-site.pivotX)+pose.c*(site.pivotY-ice.y);
            assert(ice.matches(site,pose.c,pose.s,px,py));
            assert(!ice.matches(site,pose.c,pose.s,px+16,py));
        }
    }
    assert(crossings==4);
}

int main() {
    static_assert(sizeof(sites)/sizeof(*sites)==8,"crystal groups");
    static_assert(sizeof(meshes)/sizeof(*meshes)==4,"crystal models");
    for (auto& place:sites) {
        assert(place.model<4);
        assert(place.halfWidth==(place.model==0?96:place.model==2?168:128));
        assert(place.halfHeight==(place.model==2?48:80));
        compare(place);
    }
    for (auto& mesh:meshes) {
        for (unsigned j=1;j<4;++j) assert(mesh.end[j]>mesh.end[j-1]);
        assert(mesh.vertices()*36<mesh.bytes);
    }
    unsigned char sample[4],wrapped[4];
    for (int i=-256;i<256;++i) {
        const float u=i/256.f,v=-i/256.f;
        shade<64>(medal,u,v,gain[0],sample);
        shade<64>(medal,u+1,v-1,gain[0],wrapped);
        assert(sample[3]==255);
        for(int j=0;j<3;++j) assert(sample[j]==wrapped[j] && sample[j]<=gain[0][j]);
    }
    wii_crystal_pow::Drop coin{};
    coin.launch(123,40,90,2048,19);
    assert(coin.id==123 && coin.life==660 && coin.shown());
    assert(std::abs(coin.kick)>=.35f && std::abs(coin.kick)<.66f);
    for (int i=0;i<60;++i) coin.gravity();
    assert(coin.vy==-4);
    coin.land();
    assert(coin.vy==2 && coin.vx==coin.kick);
    coin.finish();
    assert(coin.turn==1024);
    coin.land();
    assert(coin.vy==1 && coin.vx==coin.kick*.5f);
    coin.land();
    assert(coin.vy==0 && coin.vx==0);
    for (int i=1;i<660;++i)coin.finish();
    assert(!coin.life && !coin.shown() && !coin.turn);
    std::puts("Eight pivots, 12,000 motion and cargo checks, block, 512 texture wraps and POW passed.");
}
