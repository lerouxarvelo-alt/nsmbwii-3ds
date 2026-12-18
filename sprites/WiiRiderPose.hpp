#pragma once
#include "WiiRiderData.hpp"

namespace riding {

struct Keyframe {
    const Pose *a,*b;
    float t;
    unsigned index;
    Keyframe(Track name,float phase) {
        auto& c=curves[name];
        float local=ice::clamp(phase,0,float(c.duration))*float(c.last)/float(c.duration);
        const unsigned n=unsigned(local);
        index=c.first+n;
        a=jointKeys+index;
        b=n<c.last?a+1:a;
        t=local-float(n);
    }
    float blend(short x,short y) const {return float(x)+(float(y)-float(x))*t;}
    float position(unsigned joint,unsigned axis) const {
        unsigned k=4*axis+3;
        return blend(a->m[joint][k],b->m[joint][k])*(1.f/256);
    }
    void matrix(unsigned joint,float* m) const {
        for(unsigned k=0;k<12;++k)
            m[k]=blend(a->m[joint][k],b->m[joint][k])*((k&3)==3?1.f/256:1.f/4096);
    }
};

struct Animation {
    Track track;
    float phase;
    unsigned egg,blink;
    bool cheek;

    void applyRider(MarioModel& rig,SkeletalModelWrapper& body) const {
        if(track>=set || egg)return;
        const auto& c=curves[track];
        const auto& table=seats[track];
        poses::Sample sample(table,phase*c.last/c.duration);
        Keyframe frame(track,phase);
        float base[12];frame.matrix(0,base);
        const bool small=rig.curPowerupId==Powerup::cSmall;
        const bool mini=rig.curPowerupId==Powerup::cMini;
        const float mag=mini?.48f:small?.68f:1.f;
        auto& offsets=saddle[rig.isLuigi?1:0];
        const int k=small?1:mini?2:0;
        for(int j=0;j<15;++j) {
            int id=rig.boneIdxs[7+j];
            if(id<0 || id>=22)continue;
            Mtx34 mat;
            body.getBoneLocalTransformMatrix(mat,id);
            sample.rotate(j,mat);
            if(!j) {
                // Wii player calcModel, USA Rev 2 801456e8..80145844:
                // Yoshi joint 1, player HIO displacement, Z -0x58e3,
                // Y -0x4000, then the paired rider CHR0 track.
                const float cs=-.573571f,sn=-.819156f;
                float pos[3];
                for(int i=0;i<3;++i)pos[i]=sample.root(i)*(mag/1024.f);
                pos[2]+=(1-mag)*15;
                for(int i=0;i<3;++i) {
                    const float* b=base+i*4;
                    const float ax=b[2],ay=-b[0]*sn+b[1]*cs,az=-b[0]*cs-b[1]*sn;
                    mat.rows[i][3]=b[3]+b[0]*offsets[k]+b[1]*offsets[4+k]+ax*pos[0]+ay*pos[1]+az*pos[2];
                }
                for(int col=0;col<3;++col) {
                    const float x=mat.rows[0][col],y=mat.rows[1][col],z=mat.rows[2][col];
                    for(int i=0;i<3;++i) {
                        const float* b=base+i*4;
                        mat.rows[i][col]=b[2]*x+(-b[0]*sn+b[1]*cs)*y+(-b[0]*cs-b[1]*sn)*z;
                    }
                }
            }
            body.setBoneLocalTransformMatrix(id,mat);
            if(j>=8 && j<14)body.setBoneLocalTransformScale(id,Vec3f(
                    sample.scale(j-8,0),sample.scale(j-8,1),sample.scale(j-8,2)));
        }
    }

    void skin(float* v) const {
        // 23 global transforms, sampled from original CHR0 and converted
        // once per draw. The extra head uses the same face bone while full.
        static float xf[23][12];
        Keyframe frame(track,phase);
        if(egg) {
            unsigned key=egg>62?61:egg-1;
            for(int k=0;k<12;++k)xf[0][k]=eggs[key][k]*((k&3)==3?1.f/256:1.f/4096);
        } else for(unsigned j=0;j<23;++j)frame.matrix(j,xf[j]);
        const bool tongue=(track==Reat || track==Reat_success || track==Reat_fail ||
                           track==RSeat || track==RSeat_success || track==RSeat_fail ||
                           ((track==Reat_successB || track==RSeat_successB) && phase<10.f));
        for(unsigned k=0;k<sizeof(rest)/sizeof(rest[0]);++k,v+=9) {
            const Vertex& ref=rest[k];
            unsigned j=ref.bone;
            bool hidden=(bool(egg)!=(k>=1523)) ||
                        (j>=16 && j<=22 && !tongue) ||
                        (cheek?(j==14 || j==15):j==23);
            if(hidden) {
                v[0]=v[1]=v[2]=0;
                v[3]=v[4]=0;v[5]=1;
                continue;
            }
            if(j==23)j=14;
            if((k>=1121 && k<1154) || (k>=1490 && k<1523)) {
                // Eyes alone select other cells of the texture atlas.
                // U/V are restored from their authored values each time.
                const auto& uv=eyes[k>=1490?k-1490:k-1121];
                v[6]=uv[0]*(1.f/65536)+(blink==1?.25f:0);
                v[7]=uv[1]*(1.f/65536)+(blink==2?.5f:0);
            }
            const float x=ref.p[0]*(1.f/1024),y=ref.p[1]*(1.f/1024),z=ref.p[2]*(1.f/1024);
            const float nx=ref.n[0]*(1.f/127),ny=ref.n[1]*(1.f/127),nz=ref.n[2]*(1.f/127);
            const float* m=xf[j];
            for(unsigned l=0;l<3;++l,m+=4) {
                v[l]=m[0]*x + m[1]*y + m[2]*z + m[3];
                v[l+3]=m[0]*nx + m[1]*ny + m[2]*nz;
            }
        }
    }
};
} // namespace riding
