#include "WiiRemote.hpp"
#include <cassert>
#include <cstdio>

using namespace wii_remote;

template<unsigned N>
static void track(const Point (&path)[N]) {
    Trolley t{};
    for(auto node:path)assert(height(path,node.x)==node.y);
    const auto start=path[0],end=path[N-1];
    for(int n=0;n<150;++n)t.tick(path,start.x-32,false,false,false);
    assert(!t.started && t.x==start.x);
    for(int n=0;n<100;++n)t.tick(path,start.x+8,true,true,false);
    assert(t.started && t.x==start.x+100 && t.speed>1.3f);
    for(int n=0;n<220;++n)t.tick(path,start.x+8,true,false,true);
    assert(t.x==start.x && t.speed< -1.3f);
    for(float camera=start.x;camera<end.x+128;camera+=.375f) {
        t.tick(path,camera,true,false,false);
        assert(t.x>=start.x && t.x<=end.x);
        assert(t.x>camera-92.01f || t.x==end.x);
        assert(t.x<camera+92.01f);
    }
    assert(t.x==end.x && t.y==end.y);
}

int main() {
    track(first);
    track(second);
    // The last platform overlaps the landing without sealing the exit.
    constexpr unsigned right=second[sizeof(second)/sizeof(Point)-1].x+13*8;
    static_assert(right>4000 && right<=4080-48,"Clearance to 8-5 pipe");
    assert(height(first,1656)==432);
    assert(height(second,2856)==416);
    std::puts("8-5 remote platforms: acceleration, steering, camera limits and rails passed.");
}
