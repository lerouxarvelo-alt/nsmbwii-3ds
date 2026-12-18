#pragma once
#include "PoseTrack.hpp"

// Packed quaternion rows shared by player and course rigs.
namespace poses {
struct JointFrame {
    const Channel* columns;
    const unsigned short *a,*b;
    float t;
    JointFrame(const Table& s,float frame) {
        const float f=frame>0.f ? (frame<s.last ? frame : float(s.last)) : 0.f;
        int i=int(f);
        columns=s.columns;
        a=s.row(i);
        b=i<s.last?a+s.stride:a;
        t=f-i;
    }
    float blend(short x,short y) const {return x+(y-x)*t;}
    float scalar(unsigned i) const {
        const auto& c=columns[i];
        return blend(c.read(a),c.read(b));
    }
    // Shortest arc normalized linear interpolation. Division by the norm
    // squared also cancels quantization error in the source quaternion.
    template<class Matrix> void rotate(int joint,Matrix& m) const {
        short u[4],v[4];
        float dot=0;
        for(int i=0;i<4;++i) {
            const auto& c=columns[4*joint+i];
            u[i]=c.read(a); v[i]=c.read(b);
            dot+=float(u[i])*v[i];
        }
        float k=dot<0?-t:t;
        float x=(1-t)*u[0]+k*v[0],y=(1-t)*u[1]+k*v[1];
        float z=(1-t)*u[2]+k*v[2],w=(1-t)*u[3]+k*v[3];
        float f=2.f/(x*x+y*y+z*z+w*w);
        auto& r=m.rows;
        r[0][0]=1-f*(y*y+z*z); r[0][1]=f*(x*y-z*w); r[0][2]=f*(x*z+y*w);
        r[1][0]=f*(x*y+z*w); r[1][1]=1-f*(x*x+z*z); r[1][2]=f*(y*z-x*w);
        r[2][0]=f*(x*z-y*w); r[2][1]=f*(y*z+x*w); r[2][2]=1-f*(x*x+y*y);
    }
};
}
