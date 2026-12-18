// Standalone C++17 tests. Use -I /path/to/nsmb2-headers/include for SoundId.h.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include "../src/PoseBlend.hpp"
#include "../src/SuitAudio.hpp"

struct Matrix {float rows[3][4];};
static bool near(float a,float b) {return std::abs(a-b)<.00001f;}
static void rotationTests() {
    using namespace poses;
    // Check four branches of matrix decoding, half turns and the q/-q seam.
    Matrix m{};
    for(int a=0;a<360;a+=3)for(int b=0;b<360;b+=3) {
        float pitch=a*.00872664626f,yaw=b*.00872664626f;
        float u=std::sin(pitch),v=std::cos(pitch),c=std::cos(yaw),s=std::sin(yaw);
        Rotation q{u*c,s*v,-u*s,v*c};
        q.write(m);
        Rotation r=Rotation::read(m);
        assert(near(std::abs(q.dot(r)),1));
        Rotation antipode{-r.x,-r.y,-r.z,-r.w};
        assert(near(std::abs(q.dot(q.mix(antipode,.5f))),1));
        r.mix({0,0,0,1},.47f).write(m);
        for(int i=0;i<3;++i)for(int j=0;j<3;++j) {
            float dot=0;
            for(int k=0;k<3;++k)dot+=m.rows[i][k]*m.rows[j][k];
            assert(near(dot,i==j?1:0));
        }
        auto& x=m.rows[0];
        auto& y=m.rows[1];
        auto& z=m.rows[2];
        float determinant=x[0]*(y[1]*z[2]-y[2]*z[1])-x[1]*(y[0]*z[2]-y[2]*z[0])+x[2]*(y[0]*z[1]-y[1]*z[0]);
        assert(near(determinant,1));
    }
    std::puts("PASS  14,400 joint rotations, unit length, handedness and shortest paths");
}
static void handoffs() {
    using namespace poses;
    Mixer m{};
    int rig=0,body=1;
    assert(m.phase(10,Pipe,&rig,&body)==1);
    m.valid=1;
    Matrix a{};
    Rotation{0,0,0,1}.write(a);
    m.last.part[0].sample(a);
    float prior=0;
    for(unsigned i=1;i<=10;++i) {
        float t=m.phase(10+i,Swimmer,&rig,&body);
        assert(t>prior && t-prior<.15f && near(m.phase(10+i,Swimmer,&rig,&body),t));
        prior=t;
        Rotation{0,1,0,0}.write(a);
        a.rows[1][3]=10;
        auto& dst=m.last.part[0];
        dst.sample(a);
        dst.toward(m.origin.part[0],a,t);
        assert(near(dst.y,10*t) && near(dst.rot.dot(dst.rot),1));
    }
    assert(prior==1 && !m.length);
    assert(m.phase(21,WaterShot,&rig,&body)<1);
    m.last.part[0].y=8.375f;
    m.last.scale[3][1]=1.6f;
    assert(m.phase(22,Pipe,&rig,&body)<1);
    assert(m.origin.part[0].y==8.375f && m.origin.scale[3][1]==1.6f);
    assert(m.phase(23,Idle,&body,&body)==1 && !m.valid);
    m.valid=1;
    assert(m.phase(24,Lift,&body,&rig)==1 && !m.valid);
    m.valid=1;
    assert(m.phase(28,Throw,&body,&rig)==1 && !m.valid);
    m.valid=1;
    m.clear();
    assert(!m.valid && !m.length && m.rig==nullptr);
    std::puts("PASS  ten-frame swim handoff, repeated draws, interruptions, model swaps and area reset");
}
static void pipes() {
    for(bool luigi:{false,true}) {
        poses::PipeClearance p{};
        p.step(true,true,true,true,0,luigi);
        p.step(true,false,true,true,100,luigi);
        assert(p.offset()==0);
        for(int i=1;i<=26;i++) {
            float was=p.offset();
            p.step(true,false,true,true,100-i*.75f,luigi);
            assert(p.offset()>=was && p.offset()-was<.7f);
        }
        assert(p.offset()==(luigi?10.5f:7.5f));
        for(int i=0;i<26;i++) {
            float was=p.offset();
            p.step(true,false,false,true,80-i*.75f,luigi);
            assert(p.offset()<=was && was-p.offset()<.76f);
        }
        assert(!p.leaving && p.offset()==0);
        for(int dir:{0,1}) {
            p.step(true,true,true,true,0,luigi);
            for(int i=0;i<25;i++)p.step(true,false,true,true,dir*i,luigi);
            assert(p.offset()==0);
        }
        p.step(true,true,true,true,0,luigi);
        p.step(true,false,true,true,0,luigi);
        p.step(true,false,true,true,-19,luigi);
        assert(p.offset()>0);
        p.step(false,false,false,true,-19,luigi);
        assert(!p.leaving && !p.inside && !p.drop);
    }
    std::puts("PASS  downward exit for both heights, upward and side exits and suit cancellation");
}
static void routing() {
    using namespace outfit;
    Moves m{};
    Channel channel{};
    assert(!channel.consumeGrowth(Plain));
    channel.growth=Penguin;
    assert(channel.consumeGrowth(Penguin) && !channel.consumeGrowth(Penguin));
    channel.growth=Propeller;
    assert(!channel.consumeGrowth(Ice) && !channel.consumeGrowth(Propeller));
    for(auto move:{Free,Spin,Twirl,Rise,Glide,Drill,Belly,Paddle,Land}) {
        m.mode=move;
        assert(!channel.suppress(m,SE_PLY_DOKAN_IN_OUT));
        assert(!channel.suppress(m,SE_PLY_WATER_DOKAN_IN_OUT));
        assert(!channel.suppress(m,SE_PLY_CHANGE_SMALL));
        assert(!channel.suppress(m,SE_VOC_LU_MOTIAGE));
        assert(!channel.suppress(m,SE_O_Coin_GET));
        assert(channel.suppress(m,SE_PLY_JUMP)==(move==Spin||move==Rise||move==Belly));
        for(unsigned cue=SE_PLY_SLIP;cue<=SE_PLY_BRAKE_WATER;cue++)
            assert(channel.suppress(m,cue)==(move==Belly));
        assert(!channel.suppress(m,SE_PLY_LAND_WATER));
        assert(channel.suppress(m,SE_PLY_QUAT)==(move==Belly));
        assert(channel.suppress(m,SE_PLY_SWIM)==(move==Paddle));
        assert(channel.suppress(m,SE_PLY_SWIM_KICK)==(move==Paddle));
        assert(channel.suppress(m,SE_PLY_ROLLING)==(move==Drill||move==Land));
        assert(channel.suppress(m,SE_PLY_HIP_ATTACK)==(move==Drill||move==Land));
    }
    m.mode=Paddle;
    for(int i=0;i<48;i+=2) {
        channel.tick();channel.tick();
        assert(channel.suppress(m,SE_O_Block_HIT)==bool(i));
    }
    for(int i=0;i<8;i++)channel.tick();
    assert(!channel.suppress(m,SE_O_Block_HIT));
    m.mode=Free;m.event=DrillHit;
    channel.start(m);
    assert(!channel.bumps);
    for(int i=0;i<5;i++) {
        assert(channel.suppress(m,SE_PLY_HIP_ATTACK));
        channel.tick();
    }
    assert(!channel.suppress(m,SE_PLY_HIP_ATTACK));
    assert(floorStep(SE_PLY_FOOTNOTE_WOOD) && floorStep(SE_PLY_FOOTNOTE_ROCK_L));
    assert(!floorStep(SE_PLY_FOOTNOTE_WATER) && !floorStep(SE_PLY_FOOTNOTE_ROCK_CLIMB_L));
    assert(floorLand(SE_PLY_LAND_WOOD) && !floorLand(SE_PLY_LAND_WATER));
    std::puts("PASS  sound routing, single transformations, slide, drill, swim and material exceptions");
}
static void swimCast() {
    using namespace poses;
    // The tip uses wrist_l1 after the pose mixer, including a new tilt if a
    // paddle is interrupted. A prior room or a different player cannot fire it.
    Mixer m{};
    int rig=0;
    Mixer::Point p;
    assert(!m.flipper(&rig,48,p));
    m.rig=&rig; m.current=WaterShot; m.stamp=48; m.valid=0x7fff;
    for(auto& bone:m.last.part)bone.rot={0,0,0,1};
    for(auto& s:m.last.scale)for(float& f:s)f=1;
    m.last.part[0].y=8;
    m.last.part[0].z=-1;
    m.last.part[8].x=2;
    m.last.part[9].x=5;
    m.last.part[10].x=5;
    m.last.scale[0][0]=.8f;
    m.last.part[0].rot={0,-.70710678f,0,.70710678f};
    assert(m.flipper(&rig,49,p));
    assert(near(p.y,8) && near(p.z,13) && near(p.x,0));
    assert(!m.flipper(nullptr,48,p));
    assert(!m.flipper(&rig,50,p));
    m.current=Pipe;assert(!m.flipper(&rig,48,p));
    m.current=WaterShot;m.valid&=~(1<<10);assert(!m.flipper(&rig,48,p));
    for(int a=-15872;a<=15872;a+=128) {
        assert(castPitch(0,a)==a && castPitch(19,a)==a);
        assert(std::abs(castPitch(8,a)-9830)<570);
    }
    // Two simultaneous casts can start on opposite sides. Bounds, gravity
    // and the bounce must not be affected by the visual release offset.
    ice::Shot s{{8,9,3,6},3.6f,-3.f,124,false,true,1};
    assert(near(s.drawX(),8) && near(s.drawY(),12));
    assert(near(s.castScale(),1));
    s.handX=6; s.handY=-6;
    for(int k=0;k<6;++k) {
        s.life=124-k;
        assert(near(s.castScale(),k==0?.64f:k==1?.85f:1.f));
        assert(near(s.body.x,8) && near(s.body.y,9));
        assert(near(s.drawX(),14.f-1.2f*k) && near(s.drawY(),6.f+1.2f*k));
    }
    s.life=124;s.bounced=true;assert(near(s.castScale(),1) && near(s.drawX(),8) && near(s.drawY(),12));
    s.bounced=false;s.wet=false;assert(near(s.drawX(),8) && near(s.drawY(),12));
    std::puts("PASS  Penguin flipper position, pitch, release timing, bounce and stale rig guards");
}
int main() {rotationTests();swimCast();handoffs();pipes();routing();}
