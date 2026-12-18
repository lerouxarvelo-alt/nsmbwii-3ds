#include <initializer_list>
#include <cassert>
#include <cstdio>
#include <cmath>
#include "rider_fixture.hpp"
int main(int argc,char** argv){
    using namespace riding;
    constexpr unsigned n=sizeof(rest)/sizeof(rest[0]);
    static_assert(n==1676 && sizeof(Vertex)==10);
    static float v[n*9];
    MarioModel rig;
    SkeletalModelWrapper body;
    FILE* f=std::fopen(argc>1?argv[1]:"framebuffer.bin","wb");
    assert(f);
    unsigned frames=0;
    for(auto track:{Rwait,Rrun,RFjump,Reat,RSeat,Reat_success,set}) {
        for(unsigned i=0;i<=curves[track].duration;++i){
            Animation a{track,float(i),0,0,false};
            a.skin(v);
            a.applyRider(rig,body);
            for(unsigned j=0;j<n;++j){
                auto* p=v+j*9;
                for(unsigned k=0;k<6;++k)assert(std::isfinite(p[k]) && std::abs(p[k])<128);
            }
            if((track==Rwait && i==0) || (track==Rrun && i==20) ||
               (track==RFjump && i==20) || (track==Reat && i==20) ||
               (track==RSeat && i==20) || (track==Reat_success && i==8) ||
               (track==set && i==20)) {
                auto& s=body.matrix[7].rows;
                std::printf("Track %d, frame %u, rider origin (%.2f %.2f %.2f)\n",track,i,s[0][3],s[1][3],s[2][3]);
                std::fwrite(v,4,n*9,f);
                std::fwrite(&body.matrix[7],sizeof(Mtx34),15,f);
            }
            ++frames;
        }
    }
    std::fclose(f);
    for(unsigned i=1;i<=62;++i) {
        Animation a{Rwait,0,i,0,false};
        a.skin(v);
        for(unsigned j=0;j<1523;++j)assert(v[9*j]==0);
        ++frames;
    }
    Animation cheeks{Rwait,0,0,2,true};cheeks.skin(v);
    assert(v[1490*9+7]>=.5f);
    std::printf("Checked %u complete animated mesh frames\n",frames);
}
