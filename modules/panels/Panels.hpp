#pragma once

// Pure rules for an 18-panel matching game. Rows refer to the local
// course's card table. The 3DS adapter supplies motion, audio and input.
namespace panels {
enum Face : unsigned char { Big, Tiny, Flame, Frost, Bird, Rotor, Spark, King, Child, FaceCount };
enum Outcome : unsigned char { Play, Sweep, Lost };
struct Board {
    const unsigned char* faces;
    unsigned int seen;
    unsigned char count[FaceCount];
    unsigned char pairs;
    unsigned char safe;
    Outcome result;
    static constexpr int columns=6, rows=3;
    static constexpr float cx(int i) {return 396.f+40.f*(i%columns);}
    static constexpr float depth(int i) {return 258.f+44.f*(i/columns);}
    static int select(float x,float y) {
        float dx=x-cx(0)+20.f,dy=y-depth(0)+22.f;
        if(!(dx>=0.f&&dx<columns*40.f&&dy>=0.f&&dy<rows*44.f))return -1;
        return int(dx/40.f)+columns*int(dy/44.f);
    }
    bool open(int i) const {
        return unsigned(i)<rows*columns && (seen&(1u<<i));
    }
    int flip(int i) {
        if(!faces||result!=Play||unsigned(i)>=rows*columns||open(i))return -1;
        const unsigned face=faces[i];
        if(face>=FaceCount)return -1;
        seen|=1u<<i;
        const int n=++count[face];
        if(face==King||face==Child){
            if(n==2)result=Lost;
        }else{
            if(n%2==0)++pairs;
            if(++safe==14)result=Sweep;
        }
        return int(face);
    }
};
}
