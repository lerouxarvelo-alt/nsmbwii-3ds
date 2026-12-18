#pragma once
#include "IceCore.hpp"
struct Vec3f {float x,y,z;Vec3f(float a=0,float b=0,float c=0):x(a),y(b),z(c){}};
struct Mtx34 {float rows[3][4];};
enum class Powerup {cSmall,cMini,cBig,cFire};
struct MarioModel {
    bool isLuigi=false;
    int boneIdxs[22]={};
    Powerup curPowerupId=Powerup::cBig;
    Mtx34 baseMtxSRT{};
    MarioModel(){for(int i=0;i<22;i++)boneIdxs[i]=i;}
};
struct SkeletalModelWrapper {
    Mtx34 matrix[22]={};
    void setBoneLocalTransformScale(int,const Vec3f&){}
    void getBoneLocalTransformMatrix(Mtx34& m,int i){m=matrix[i];}
    void setBoneLocalTransformMatrix(int i,const Mtx34& m){matrix[i]=m;}
};
#include "CarryPose.hpp"
#include "WiiRiderPose.hpp"
