#pragma once
#include "WiiTracks.hpp"
#include "JointFrame.hpp"

// Map by the game's bone index table. This survives the 3DS additions
// (hat, hair, tail, hand shapes) without changing those meshes.
namespace poses {
using ice::Motion;
using ice::Act;
struct Sample : JointFrame {
    using JointFrame::JointFrame;
    explicit Sample(const Motion& m,bool penguin=false):
        JointFrame((penguin?penguinCarry:clips)[unsigned(m.action)],m.frame) {}
    float root(int i) const {return scalar(60+i);}
    float hand(int i) const {return scalar(81+i)*(1.f/1024);}
    float scale(int j,int k) const {return scalar(63+3*j+k)*(1.f/16384);}
};
inline void yaw(float& x,float& z,int age) {
    float s=spin[age][0]*(1.f/32767),c=spin[age][1]*(1.f/32767);
    float v=x*c+z*s;z=z*c-x*s;x=v;
}
inline float horizontal(const Motion& m,const MarioModel& rig,bool penguin=false) {
    Sample samp(m,penguin);
    float x=samp.hand(0),z=samp.hand(2);
    if(m.lifting())yaw(x,z,m.age);
    auto& base=rig.baseMtxSRT.rows[0];
    return x*base[0]+z*base[2];
}
inline void apply(const Motion& m,MarioModel& rig,SkeletalModelWrapper& dst,bool penguin=false) {
    Sample samp(m,penguin);
    const bool air=m.air && !m.throwing();
    for(int j=0;j<15;++j) {
        if(air && j>0 && j<7)continue; // native kick and jump legs
        int id=rig.boneIdxs[7+j];
        if(id<0 || id>=22)continue;
        Mtx34 mat;
        dst.getBoneLocalTransformMatrix(mat,id);
        samp.rotate(j,mat);
        if(j==0) {
            float k=rig.curPowerupId==Powerup::cSmall?.68f:1.f;
            for(int i=0;i<3;i++)
                mat.rows[i][3]=samp.root(i)*(1.f/1024)*k;
            if(m.lifting())for(int i=0;i<4;++i)yaw(mat.rows[0][i],mat.rows[2][i],m.age);
        }
        dst.setBoneLocalTransformMatrix(id,mat);
        if(j>=8 && j<14)
            dst.setBoneLocalTransformScale(id,Vec3f(samp.scale(j-8,0),samp.scale(j-8,1),samp.scale(j-8,2)));
    }
}
} // namespace poses
