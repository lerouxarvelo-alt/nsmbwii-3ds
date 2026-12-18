#pragma once
#include "Copy.hpp"

#include "FrostAtlas.hpp"
#include "SuitCore.hpp"
#include "WiiWind.hpp"
#include "gfx/SimpleRenderer.h"

extern "C" u32 nngxGetPhysicalAddr(const void*);
namespace art {
struct Region { float x,y,w,h; };
constexpr Region flowerArt{0,0,64,64},glass{64,0,64,64},snowball{0,64,48,48};
constexpr Region mist{48,64,48,48},spark{96,64,32,32},bubble{96,96,32,32};
constexpr Region white{3,117,8,8},fracture{49,112,46,16};

// Events live independently of the source actor. A defeated enemy may
// already have been removed by the time the first fragments are drawn.
enum class Event : unsigned char { Cast, Crack, Spray, Flash };
struct Flurry {
    float x,y,size;
    unsigned age;
    Event event;
    bool active() const {return age>0 && age<=(event==Event::Crack ? 21u:event==Event::Flash ? 6u:12u);}
};
struct Flurries {
    Flurry ring[5];
    unsigned write;
    void start(const ice::Box& b,Event event) {
        auto& f=ring[write];
        if(++write>=5) write=0;
        f={b.x,b.y+b.h*.5f,ice::clamp((b.r*2+b.h)/36,.72f,1.55f),1,event};
    }
    bool active() const {for(auto& f:ring) if(f.active())return true;return false;}
    void tick() {for(auto& f:ring) if(f.active())++f.age;}
};

struct Painter {
    SimpleRenderer* renderer;
    u8* data;
    float depth;
    bool init(SimpleRenderer* r,sead::Heap* heap) {
        renderer=r;
        // Like the engine's vertex buffers, the image must be in linear memory.
        data=new(heap,128) u8[sizeof(atlas)+sizeof(wind)];
        if(!data)return false;
        u32 addr=nngxGetPhysicalAddr(data);
        if(!addr) { delete[] data; data=nullptr; return false; }
        copyBytes(data,atlas,sizeof(atlas));
        copyBytes(data+sizeof(atlas),wind,sizeof(wind));
        sead::TextureCtrGR tex;
        tex.width=128;
        tex.height=256;
        tex.physicalAddr=addr;
        tex.format=4; // PICA RGBA4
        tex.maxLodLevel=0;
        // The renderer copies the descriptor into the command buffer.
        // 6 nine-slice shells with details, two trails, flower, player,
        // and up to five short independent sprays.
        r->initialize(heap,tex,192);
        return true;
    }
    void clear() {
        if(data)delete[] data;
        renderer=nullptr;
        data=nullptr;
    }
    void put(Region uv,float x,float y,float w,float h,float z,float opacity=1.f,int rot=0) {
        renderer->setColor(sead::Color4f(1,1,1,opacity));
        renderer->drawQuad(Vec3f(x,y,depth+z),Vec2f(w,h),
            Vec2f((uv.x+.5f)/128,(256.f-uv.y-uv.h+.5f)/256),
            Vec2f((uv.w-1)/128,(uv.h-1)/256),Vec3i(0,0,rot),Vec3f(1,1,1),depth+z);
    }
    static float wave(unsigned n) {
        const int m=n%64;
        const float t=((m<32?m:64-m)-16)*.0625f;
        return t*(2-ice::absval(t));
    }
    void suit(const outfit::Moves& m,const ice::Box& b,unsigned frame) {
        using namespace outfit;
        float x=b.x,y=b.y,k=wave(frame*3u);
        if(m.spinning()) {
            const bool half=m.mode==Twirl;
            const bool drill=m.mode==Drill;
            const bool lift=m.mode==Rise;
            const float factor=b.h<13?.6f:b.h<20?.8f:1.f;
            const float center=y+(m.flying()?14.f:14.f*factor);
            int n=half?int(m.turn>>13)&3:int(m.turn>>12)&7;
            Region arc={float((n&1)*64),128.f+float((n>>1)*16)+(half?64.f:0.f),64,16};
            float a=half?.82f:m.mode==Glide?(m.fast?.72f:.32f):.85f;
            if(half && m.age>8)a*=float(13-m.age)*.2f;
            if(m.mode==Spin && m.age>24)a*=float(30-m.age)/6.f;
            const int slant=(m.dir>0?1:-1)*72000000;
            const float width=(drill?30.f:lift?42.f:half?35.f:43.f)*factor;
            put(arc,x,center+k*1.5f,width,12*factor,11,a,slant);
            if(m.flying()) {
                float column=drill?17.f:lift?-3.f:7.f;
                if(m.fast || lift || drill)
                    put(arc,x,y+column+2*k,width*.77f,10,10,a*.7f,-slant);
                if(drill || lift) {
                    for(int i=0;i<3;++i) {
                        float t=float((frame*2+i*9)%26);
                        float d=i==1?-1.f:1.f;
                        put({96,224,32,32},x+d*(9+wave(frame*2+18*i)*4),
                            y+(drill?12+t:19-t),1.8f,15,10,.58f-t*.02f,d*33000000);
                    }
                }
            }
        } else if(m.mode==Belly && !m.heldJump && m.onWater) {
            put({m.dir>0?0.f:32.f,224,32,32},x-m.dir*(15+k),y+5,
                23.f,17.f+k*3,8,1.f);
            for(int j=0;j<3;++j) {
                float t=float((frame+j*5)%15);
                put(bubble,x-m.dir*(9+t*1.9f),y+t*(2-.13f*t),4,4,10,1-t/16.f);
            }
        } else if(m.mode==Paddle && (m.burst || ice::absval(m.x)>.8f)) {
            for(int j=0;j<3;++j) {
                float t=float((frame+j*8)%24);
                float side=float(m.dir)*(ice::absval(m.x)>.3f?9.f:2.f);
                float size=(m.burst?5.f:3.f)-t*.065f;
                put(bubble,x-side-m.x*t*.43f+2*k,y+8+(1-m.y)*t*.42f,size,size,9,1-t/24.f);
            }
        } else if(m.mode==Land) {
            float n=float(m.age);
            put({64,224,32,32},x,y+6,26+n*2,10+n,10,(12-n)*.063f);
        }
    }
    void bud(const ice::Box& b,unsigned frame) {
        float y=b.y+8.f+.65f*wave(frame),x=b.x+.5f*wave(frame+18);
        put(mist,x,y+2,25,23,1,.54f);
        put(flowerArt,x,y,18.5f,18,2,1,int(wave(frame)*34000000));
        float k=wave(frame*2);
        put(spark,x+9,y+4+2*k,4+k*2,6+k*2,3);
        put(spark,x-8.5f,y+1-k*2,3-k*2,5-k*2,3);
    }
    void encase(const ice::Block& b,unsigned frame,int index) {
        const auto& r=b.body;
        const float x=r.x+(b.cracking()?((frame&4)?.65f:-.65f):0);
        float y=r.y+r.h*.5f;
        const float w=r.r*2+1,h=r.h+1;
        if(b.phase==ice::Phase::Melting) {
            const float a=float(b.time)/30;
            put(glass,x,y,w*a,h*a,14,a);
            put(mist,x,y+h*.45f+(1-a)*15,w,h*.8f,15,a*.72f);
            return;
        }
        if(w>28 || h>28) {
            // Draw a fixed-width bevel around oversized or long actors.
            const float xs[]={-w*.5f, -w*.5f+4, w*.5f-4, w*.5f};
            const float ys[]={h*.5f, h*.5f-4, -h*.5f+4,-h*.5f};
            const float cut[]={0,14,50,64};
            for(int v=0;v<3;v++) for(int u=0;u<3;u++) {
                put({64+cut[u],cut[v],cut[u+1]-cut[u],cut[v+1]-cut[v]},
                    x+(xs[u]+xs[u+1])*.5f,y+(ys[v]+ys[v+1])*.5f,
                    xs[u+1]-xs[u]+.24f,ys[v]-ys[v+1]+.24f,14);
            }
        } else put(glass,x,y,w,h,14);
        float gleam=wave(frame+index*19);
        put(spark,x-.34f*w,y+.31f*h,4+gleam*2,5+gleam*2,15);
        if(gleam<0) put(spark,x+.37f*w,y-.29f*h,4,6,15,-gleam);
        if(b.cracking()) {
            put(fracture,x,y+.14f*h,w*.86f,h*.33f,16,.95f);
            put(fracture,x+1,y-.13f*h,h*.68f,w*.3f,16,1,0x40000000);
        }
        if(b.phase==ice::Phase::Buoyant && b.dy>.25f) {
            put(bubble,x+r.r-1,r.y-2-float(frame%12)*.45f,3,3,13);
            put(bubble,x-r.r+2,r.y-3,2,2,13);
        }
        if(b.phase==ice::Phase::Sliding)
            put(mist,x-b.dx*2,y,w,h*.85f,13,.68f);
    }
    void spray(const Flurry& f) {
        if(!f.active())return;
        if(f.event==Event::Flash) {
            const float t=float(f.age-1),opacity=(6-t)/6.f;
            put(mist,f.x,f.y,10+t,9+t,8,opacity*.58f);
            put(spark,f.x-1-t*.5f,f.y+t*.45f,3,5,9,opacity);
            return;
        }
        const bool smash=f.event==Event::Crack;
        const bool water=f.event==Event::Spray;
        const float t=float(f.age-1),fade=1.f-t/(smash?21.f:12.f);
        const float r=f.size;
        if(!water && t<8)
            put(mist,f.x,f.y,(22+t*3)*r,(19+t*2)*r,17,(1-t/8)*.94f);
        static constexpr float vx[]={-1.25f,-.82f,-.35f,.22f,.74f,1.25f};
        static constexpr float vy[]={.44f,1.48f,-.35f,1.88f,-.58f,1.06f};
        for(int n=0;n<6;++n) {
            float x=f.x+vx[n]*(4+t)*r;
            float y=f.y+(vy[n]*(3+t)-(smash?.085f:.042f)*t*t)*r;
            float k=fade*r;
            if(water) {
                y=f.y+(1.2f+vy[n]*.5f)*t-.13f*t*t;
                put(n%2?bubble:spark,x,y,5*k,6*k,18,fade);
            } else if(smash) {
                int turn=int((unsigned(n)*7u+f.age*(n%2?1u:31u))<<27);
                put(glass,x,y,6*k,8*k,18,fade,turn);
                if(n%2==0)put(spark,x-1,y+1,4*k,7*k,19,fade);
            } else {
                put(spark,x,y,4*k,8*k,18,fade);
            }
        }
    }
    void waterTrail(const ice::Shot& s,unsigned frame) {
        if(s.wet && s.count>=3 && s.past(3).wet) {
            const auto& p=s.past(3);
            put(bubble,p.x,p.y+wave(frame*3)*1.5f,4,4,6,.81f);
        }
    }
    void ball(const ice::Shot& s,unsigned frame) {
        const float x=s.drawX(),y=s.drawY();
        for(unsigned j=s.count;j>0;--j) {
            const auto& sample=s.past(j);
            float k=float(j),tx=sample.x,ty=sample.y;
            put(mist,tx,ty,10-k,9-k,4,.74f-k*.12f);
            if(j%2==0) put(sample.wet?bubble:spark,tx,ty+wave(3*frame+j*13)*2,4,4,5);
        }
        const float k=s.castScale();
        put(mist,x,y,18*k,18*k,6,.85f);
        put(snowball,x,y,10*k,10*k,7);
        put(spark,x-2*k,y+2*k,(4+wave(frame*4))*k,(6+wave(frame*4))*k,8);
    }
};
} // namespace art
