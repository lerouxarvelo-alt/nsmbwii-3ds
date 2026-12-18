// c++ -std=c++14 -O2 larry_shell_test.cpp -o larry_shell_test && ./larry_shell_test
#define HOST_LARRY_SHELL
#include "WiiLarryShell.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace larry_shell;

static float update(float vx,float target) {
    float increment=target-vx;
    if(increment>acceleration)return vx+acceleration;
    if(increment<-acceleration)return vx-acceleration;
    return target;
}

static void simulate(float x,bool left) {
    float vx=left?-2.f:2.f, target=vx;
    bool finished=false;
    unsigned turns=0;
    for(unsigned frame=0;frame<240;++frame) {
        const auto m=next(x,vx,target,left,frame);
        if(frame==0)assert(m.vx==0);
        if(frame>0 && m.target!=target)++turns;
        vx=update(m.vx,m.target);
        x+=vx;
        target=m.target;
        assert(std::fabs(vx)<=speed && std::fabs(x)<108);
        if(m.finish) {
            assert(frame>=200 && frame<=226 && turns>=1);
            assert(vx*target>0);
            finished=true;
            break;
        }
    }
    assert(finished);
}
int main() {
    for(int offset=-104;offset<=104;++offset) {
        simulate(float(offset),true);
        simulate(float(offset),false);
    }
    assert(next(110,0,0,false,0).target<0);
    assert(next(-110,0,0,true,0).target>0);
    assert(next(0,0,0,false,0).vx==0);
    assert(!next(80,2.5f,2.5f,false,200).finish);
    assert(next(-60,2.5f,2.5f,false,200).finish);
    assert(!next(80,-1.f,-2.5f,false,199).finish);
    std::puts("Larry shell checks passed");
}
