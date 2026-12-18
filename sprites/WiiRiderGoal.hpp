#pragma once
#include "WiiRider.hpp"

namespace riding {
// The goal director still owns the flag, score, player position, doors and
// save event. Follow the native animation changes, including a short slide
// when the pole was reached near its base.
struct Goal {
    enum class Step : unsigned char { None, Catch, Slide, Turn, Jump, Land, Stamp, Celebrate, Walk, Leave };
    Step state;
    unsigned age,elapsed;
    float parkX,parkY;
    bool active() const {return state!=Step::None;}
    bool leaving() const {return state==Step::Leave;}
    bool hopping() const {return leaving() && age<20;}

    static Step action(AnimId anim) {
        switch(anim) {
          case AnimId::cGoalStart:return Step::Catch;
          case AnimId::cGoalWait:
          case AnimId::cGoalPoleDown:return Step::Slide;
          case AnimId::cGoalPose:return Step::Turn;
          case AnimId::cGoalJump:return Step::Jump;
          case AnimId::cGoalJumpEd:return Step::Land;
          case AnimId::cStamp:return Step::Stamp;
          case AnimId::cGoalDemo:case AnimId::cGoalDemoTail:return Step::Celebrate;
          case AnimId::cWalk:case AnimId::cRun:case AnimId::cB_Dash:return Step::Walk;
          default:return Step::None;
        }
    }
    void step(Rider& r,AnimId anim,float x,float y,int face) {
        Step next=action(anim);
        if(!active()) {
            // A jump or a running pose may be held for the first contact tick.
            if(next==Step::None || next==Step::Walk)next=Step::Catch;
        } else if(leaving() || next==Step::None)next=state;
        if(next==Step::Walk && state==Step::Celebrate)next=Step::Leave;
        if(next!=state) {
            age=0;
            state=next;
            if(leaving()) {
                parkX=r.x;parkY=r.y;
                r.state=Phase::Loose;
            }
        } else ++age;
        ++elapsed;
        ++r.cycle;
        r.x=leaving()?parkX:x;r.y=leaving()?parkY:y;
        r.dir=leaving()?1:face;
        switch(state) {
          case Step::Catch:r.animate(Rtree_start,float(age)*.55f);break;
          case Step::Slide:r.animate(Rtree_wait,float(age%75));break;
          case Step::Turn:r.animate(Rtree_pose,float(age));break;
          case Step::Jump:r.animate(Rgoal_jump,float(age)*.5f);break;
          case Step::Land:r.animate(Rgoal_jump_ed,float(age));break;
          case Step::Stamp:r.animate(Rstamp,float(age));break;
          case Step::Celebrate:r.animate(Rgoal_puton_cap,float(age));break;
          case Step::Walk:r.animate(Rrun,float((age*2)%60));break;
          case Step::Leave:
            if(age<4)r.animate(get_down,float(age));
            else r.animate(gorl_wait,float((age-4)%30));
            break;
          default:break;
        }
    }
    // In the slide Gold turns the player's model around the pole before
    // its direction flag changes. The seat and the skinned mount have to
    // use the same basis throughout the pivot, flip and cap animation.
    bool anchor(const Mtx34& base,Mtx34& m) const {
        if(!active() || leaving())return false;
        for(int row=0;row<3;++row) {
            const auto& axis=base.rows[row];
            float length2=axis[0]*axis[0]+axis[1]*axis[1]+axis[2]*axis[2];
            if(!(length2>.75f && length2<1.25f) ||
                !(ice::absval(axis[3]-m.rows[row][3])<40.f))return false;
        }
        m=base;
        return true;
    }
    void hop(MarioModel& rig,SkeletalModelWrapper& body) const {
        if(!hopping())return;
        poses::Sample sample(dismountTrack,float(age)*.5f);
        const float mag=rig.curPowerupId==Powerup::cMini?.48f:
            rig.curPowerupId==Powerup::cSmall?.68f:1.f;
        for(int j=0;j<15;++j) {
            const int id=rig.boneIdxs[7+j];
            if(id<0 || id>=22)continue;
            Mtx34 mat;
            body.getBoneLocalTransformMatrix(mat,id);
            sample.rotate(j,mat);
            if(!j)for(int i=0;i<3;++i)
                mat.rows[i][3]=sample.root(i)*(mag/1024.f);
            body.setBoneLocalTransformMatrix(id,mat);
            if(j>=8 && j<14)body.setBoneLocalTransformScale(id,Vec3f(
                sample.scale(j-8,0),sample.scale(j-8,1),sample.scale(j-8,2)));
        }
    }
};
} // namespace riding
