#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
#include "WiiWakame.hpp"
#include "WiiWakameData.hpp"

int main(int argc,char** argv) {
    using namespace wii_wakame;
    static_assert(mesh.valid(),"Bad model ranges");
    static_assert(sizeof(sites)/sizeof(*sites)==37,"Incomplete plant inventory");
    assert(argc==2);
    FILE* f=std::fopen(argv[1],"rb");
    assert(f);
    std::vector<unsigned char> data(mesh.bytes);
    assert(std::fread(data.data(),1,mesh.bytes,f)==mesh.bytes && std::fgetc(f)==EOF);
    std::fclose(f);
    const auto* rest=reinterpret_cast<const short*>(data.data()+mesh.rest);
    const auto* keys=reinterpret_cast<const short*>(data.data()+mesh.track);
    std::vector<float> stream(mesh.points*9+20,12345.f);
    unsigned kinds[5]={},inCourse=0,samples=0;
    for(const auto& site:sites) {
        assert(site.kind<5 && site.visible(site.x,-float(site.bottom),496,298));
        assert(!site.visible(site.x-340,-float(site.bottom),496,298));
        if(site.level==0x104)++inCourse;
        if(kinds[site.kind]++)continue;
        assert(site.phase(511,0)==2*((site.x+511)%100));
        assert(site.phase(711,200)==site.phase(511,0));
        for(unsigned age=0;age<200;++age) {
            Pose v={&site,site.phase(511+age,age)};
            assert(v.phase<200);
            v.write(stream.data()+10,rest,keys,site.x,-float(site.bottom));
            for(unsigned i=0;i<mesh.points;++i) {
                const float* p=stream.data()+10+i*9;
                assert(std::abs(p[0])<=85 && p[1]>=-6 && p[1]<=176);
                assert(std::isfinite(p[2]) && std::isfinite(p[3]) &&
                       std::isfinite(p[4]) && std::isfinite(p[5]));
                assert(p[6]==12345 && p[7]==12345 && p[8]==12345);
                ++samples;
            }
            for(unsigned i=0;i<10;++i)
                assert(stream[i]==12345 && stream[stream.size()-1-i]==12345);
        }
    }
    for(unsigned n:kinds)assert(n);
    assert(inCourse==16);
    std::printf("Verified %u plant samples and all 37 placements.\n",samples);
}
