// Compile with the generated header in the include path, then pass the
// resource directory containing the two generated BCRES files.
#include <cassert>
#include <cmath>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
#define LARRY_BLOCKS_HOST_TEST
#include "WiiLarryBlocks.hpp"

int main(int argc,char** argv) {
    assert(argc==2);
    using namespace larry_blocks;
    for(unsigned size=0;size<2;++size) {
        const auto& mesh=meshes[size];
        std::ifstream file(std::string(argv[1])+"/"+mesh.key+".bcres",std::ios::binary);
        std::vector<unsigned char> raw(mesh.bytes);
        assert(file.read(reinterpret_cast<char*>(raw.data()),mesh.bytes));
        const auto bind=raw;
        const auto apply=[&](float spin,unsigned ticks,float amount) {
            const float angle=6.28318530718f*yaw(spin);
            preparePose(raw.data(),mesh,size,{-496.f,ticks,spin,amount},
                        std::sin(angle),std::cos(angle));
            for(unsigned i=0;i<mesh.points;++i) {
                auto* actual=reinterpret_cast<const float*>(raw.data()+mesh.vertex+36*i);
                auto* orig=reinterpret_cast<const float*>(bind.data()+mesh.vertex+36*i);
                if(i<mesh.split)assert(std::memcmp(actual,orig,32)==0);
                assert(actual[1]==orig[1] && actual[4]==orig[4]);
                assert(actual[6]==orig[6] && actual[7]==orig[7]);
                assert(std::abs(actual[0]*actual[0]+actual[2]*actual[2]-
                                orig[0]*orig[0]-orig[2]*orig[2])<.002f);
            }
            assert(std::memcmp(raw.data(),bind.data(),mesh.vertex)==0);
            const unsigned end=mesh.vertex+36*mesh.points;
            assert(std::memcmp(raw.data()+end,bind.data()+end,mesh.bytes-end)==0);
        };
        apply(0.f,0,0.f);
        const auto idle=raw;
        apply(0.f,100,1.f);
        const auto rainbow=raw;
        assert(idle!=rainbow);
        apply(0.f,111,1.f);
        assert(raw!=rainbow);
        apply(0.f,100+period,1.f);
        assert(raw==rainbow);
        apply(turn*.5f,0,0.f);
        assert(raw!=idle);
        apply(turn,0,0.f);
        assert(raw==idle);
        for(unsigned i=0;i<turn*2;++i)apply(float(i),i,i%2?1.f:0.f);
        apply(0.f,0,0.f);
        assert(raw==idle);
    }
}
