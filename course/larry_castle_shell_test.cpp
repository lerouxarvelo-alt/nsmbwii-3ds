#define HOST_LARRY_SHELL
#define TWIN_LARRY_BLOCKS 1
#include "WiiLarryShell.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

int main() {
    using namespace larry_shell;
    assert(castleTarget(744,600,true,false,2.f,0)==-1.6f);
    assert(castleTarget(744,744,true,false,2.f,0)==-1.6f);
    assert(castleTarget(600,744,true,true,-2.f,0)==1.6f);
    assert(castleTarget(600,0,false,false,-2.f,0)==1.6f);
    assert(castleTarget(600,0,false,true,2.f,0)==-1.6f);
    for(float sign:{-1.f,1.f}) {
        assert(castleTarget(700,750,true,false,sign,1)==sign*1.6f);
        float v=0;
        for(unsigned i=0;i<300;++i) {
            v=std::fmin(v+castleAcceleration,castleSpeed);
            assert(std::fabs(v-std::fmin(.3f*(i+1),1.6f))<.00001f);
            for(unsigned k=0;k<5;++k) {
                const float x=528.f+72.f*k;
                assert(!castleStop(x+32,sign*v,i));
                assert(castleStop(x-sign*v,sign*v,i)==(i==299));
            }
        }
        for(unsigned k=0;k<5;++k) {
            const float center=528.f+72.f*k;
            assert(!castleStop(center,0.f,300));
            for(int d=-400;d<=400;++d) {
                float x=center+float(d)/100.f;
                float after=x+sign*castleSpeed;
                bool hit=center>=after-castleSpeed && center<=after+castleSpeed;
                assert(castleStop(x,sign*castleSpeed,299)==hit);
                assert(castleStop(x,sign*castleSpeed,700)==hit);
                assert(!castleStop(x,sign*castleSpeed,298));
            }
        }
    }
    // Every free run in a wall-bounded flat arena finds an exit.
    for(float sign:{-1.f,1.f})for(int x0=511;x0<=833;++x0) {
        float x=float(x0),v=0.f,target=sign*castleSpeed;
        unsigned n=0;
        for(;n<430;++n) {
            v=std::fmin(std::fabs(v)+castleAcceleration,castleSpeed)*(target<0?-1:1);
            if(castleStop(x,v,n))break;
            x+=v;
            if(x>833 || x<511) {
                x=x>833?833:511;v=-v;target=-target;
            }
        }
        assert(n>=299 && n<430);
    }
    assert(next(0,0,0,true,0).target==-2.5f);
    puts("castle shell direction, acceleration and five exit windows passed");
}
