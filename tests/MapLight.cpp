#include <cassert>
#include <cstdint>
#include <cstdio>
#include <vector>
using u8=std::uint8_t;
using u16=std::uint16_t;
#include "SurfaceCore.hpp"
#include "Lens.hpp"

int main(){
    using namespace ripples;
    Meta meta{0x464c5754,1,8,256,512,4,{0,0}};
    assert(meta.check(8,512,1024,32+256*512*4));
    assert(!meta.check(7,512,1024,32+256*512*4));
    assert(!meta.check(8,512,1024,256*512*4));
    assert(!meta.check(8,513,1024,32+256*512*4));
    assert(!meta.check(8,512,512,32+256*512*4));
    meta.width=0x80000100u;
    assert(!meta.check(8,512,1024,32+256*512*4));
    meta.width=256;
    std::vector<Light> src(256*512);
    for(unsigned i=0;i<src.size();++i)
        src[i]={u8(i%6),255,u8(i*37),u8(i*29)};
    std::vector<u16> mem(256*128+2,0xabcd);
    u16* p=mem.data()+1;
    Window w{};
    for(unsigned i=1;i<120;++i){
        int x=(17*i)%113,y=(47*i)%785;
        assert(w.dirty(x,y,i));
        w.cast(p,src.data(),meta,x,y,i);
        assert(w.left<=x&&w.top<=y&&w.left+512>=x+400&&w.top+256>=y+240);
        assert(!w.dirty(x,y,i+3)&&w.dirty(x,y,i+4));
        for(unsigned v=0;v<128;++v)for(unsigned u=0;u<256;++u){
            unsigned sx=w.left/2+u,sy=w.top/2+v;
            auto expected=sx>=256||sy>=512?0:tint(src[sy*256+sx],2*i);
            assert(p[offset(u,v)]==expected);
        }
    }
    assert(mem.front()==0xabcd&&mem.back()==0xabcd);
    for(int id=1;id<=5;++id){
        bool changed=false;
        for(int t=0;t<256;t++){
            auto color=tint({u8(id),255,12,110},t);
            changed|=color!=0;
            assert((color&15)<=9);
            assert(!tint({u8(id),0,12,110},t));
        }
        assert(changed);
    }
    auto& cam=framing::lens;
    cam.reset();
    cam.aim(211,236);
    for(int t=1;t<600;++t){
        cam.update(t,8,512,1024,false,0,false,t>470,t>301&&t<320?320-t:0,24);
        // World 8 upper spires are at y=61 and the player stands at y=236.
        assert((61-cam.y)*cam.zoom>=12);
        assert((236-cam.y)*cam.zoom<=209);
    }
    cam.reset();cam.aim(890,137);
    cam.update(1,1,1024,256,false,0,false,false,0,24);
    assert(cam.y<26&&cam.zoom<=1.52f);
    // W1's new projection places W1C0 at (890,133). Keep the whole
    // flag and the platform visible during the entry cue and the return.
    cam.reset();cam.aim(890,133);
    for(int t=1;t<=64;++t) {
        cam.update(t,1,1024,256,false,0,false,false,t<=18?19-t:0,24);
        assert((35-cam.y)*cam.zoom>=16.f);
        assert((169-cam.y)*cam.zoom<=224.f);
        assert(cam.x+400.f/cam.zoom<=1024.01f);
    }
    puts("PASS  moving light masks, camera seams at 119 origins, full castle framing and texture bounds");
}
