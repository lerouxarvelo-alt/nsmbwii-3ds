#pragma once
#include "Outfit.hpp"
#include "CarryPose.hpp"
#include "PoseBlend.hpp"

namespace outfit {
using Stage=poses::State;
// Animations where Gold already owns an attachment or an airborne move.
// A drill deliberately enters the native ground pound to break blocks.
inline bool locked(const Moves& m,AnimId a,bool hip) {
    if(m.mode!=Drill && m.mode!=Land &&
       (hip || (a>=AnimId::cHipsr && a<=AnimId::cHiped)))return true;
    return (a>=AnimId::cTreeStart && a<=AnimId::cGoalDemo) ||
           (a>=AnimId::cRopeSwing && a<=AnimId::cShootSlipEnd) ||
           a==AnimId::cDoorWalk || a==AnimId::cSwimPipe || a==AnimId::cStamp ||
           a==AnimId::cBossKeyGet || a==AnimId::cBalloonWait ||
           a==AnimId::cCarryThrow || a==AnimId::cSwimThrow ||
           (a>=AnimId::cDmNotice && a<=AnimId::cCourseIn) ||
           (a>=AnimId::cDmEscort && a<=AnimId::cRopeWalk);
}
struct Pose {
    const poses::Table* clip;
    float time;
    Stage stage;
    int pitch=0;
    bool common=false;
    bool upper=false;
    float tuck=0.f;
};
struct Playback {
    poses::Mixer blend;
    AnimId anim;
    unsigned tick,began;
    unsigned phase(AnimId a) {
        if(a!=anim) {anim=a;began=tick;}
        return tick-began;
    }
    // Gold can chain a new throw while keeping the same animation ID.
    // Start the custom track from the last visible pose in that case.
    void repeat() {
        if((anim==AnimId::cFireAt || anim==AnimId::cSwimFireAt) && tick-began>=5) {
            began=tick;
            blend.recast(tick);
        }
    }
    void reset() {tick=began=0;anim=AnimId::cInvalid;blend.clear();}
    void settle(Stage state,MarioModel& rig,SkeletalModelWrapper& body) {
        float t=blend.phase(tick,state,&rig,&body);
        if(!blend.length && state==Stage::Native && !blend.valid && rig.curPowerupId==Powerup::cMega)return;
        unsigned mask=0;
        for(int j=0;j<15;j++) {
            int id=rig.boneIdxs[7+j];
            if(id<0 || id>=22)continue;
            unsigned bit=1u<<j;
            Mtx34 m;
            body.getBoneLocalTransformMatrix(m,id);
            auto& dst=blend.last.part[j];
            dst.sample(m);
            if(t<1 && (blend.valid&bit)) {
                dst.toward(blend.origin.part[j],m,t);
                body.setBoneLocalTransformMatrix(id,m);
            }
            mask|=bit;
            if(j<8 || j>=14)continue;
            int arm=j-8;
            Vec3f scale(1,1,1);
            body.getBoneLocalTransformScale(scale,id);
            float* v=blend.last.scale[arm];
            v[0]=scale.x;v[1]=scale.y;v[2]=scale.z;
            if(t<1 && (blend.valid&bit)) {
                auto& s=blend.origin.scale[arm];
                for(int k=0;k<3;k++)v[k]=s[k]+t*(v[k]-s[k]);
                body.setBoneLocalTransformScale(id,Vec3f(v[0],v[1],v[2]));
            }
        }
        blend.valid=mask;
    }
};

inline Pose choose(const Moves& m,AnimId anim,unsigned step,bool scripted,bool pipe,bool inAir) {
    using namespace poses;
    const unsigned t=m.age;
    const float at=float(step);
    if(anim==AnimId::cSwimPipe && m.form!=Plain)
        return {&swim_pipe,float(step%15),Stage::SwimPipe,0,true};
    // Side pipes keep their own crouch walk while input and the normal
    // stride clock are frozen. Gold gives the bend five frames.
    if(suit(m.form) && (anim==AnimId::cLowWalkStart || anim==AnimId::cLowWalk)) {
        if(anim==AnimId::cLowWalkStart && m.form==Propeller)
            return {&PL_low_walk_start,scripted?(at+1)*5.f:at,Stage::Low,0,false,false,
                    scripted?4.f:0.f};
        if(anim==AnimId::cLowWalk)
            return {m.form==Propeller?&PL_low_walk:&P_low_walk,
                    scripted?float((step*3)%60):m.walk,Stage::Low,0,false,false,
                    scripted && m.form==Propeller?ice::maxf(4.f-.5f*at,0):0};
    }
    // Native movement handles alignment with pipe lips and doorways.
    if(pipe)return {nullptr,0,Stage::Pipe};
    if(suit(m.form) && anim==AnimId::cGoalDemo)
        return {m.form==Penguin?&P_goal_puton_cap:&PL_goal_puton_cap,at,Stage::Clear};
    if(m.form==Penguin && anim==AnimId::cDoorWalk)
        return {&P_door_walk,float(step%32),Stage::Door};
    if(m.form==Penguin && anim==AnimId::cStamp)
        return {&P_stamp,float(step%40),Stage::Stamping};
    if(scripted) {
        if(m.form==Penguin && (anim==AnimId::cRun || anim==AnimId::cWalk))
            return {&P_run,float((step*5)%60),Stage::Travel};
        return {nullptr,0,Stage::Pipe};
    }
    if(m.mode==Rise)return {&PL_spin_jump,t*.65f,Stage::Fly,0,true};
    if(m.mode==Glide)return m.rate>1000?Pose{&PL_spin_jump,10,Stage::Fly,0,true}:
                                        Pose{&spin_jump3,float(t%21),Stage::Fly,0,true};
    if(m.mode==Drill)return {&spin_jump2,float(t),Stage::DiveDown,0,true};
    if(m.mode==Land)return {&spin_jump_end,float(t),Stage::TouchDown,0,true};
    if(m.mode==Twirl)return {nullptr,0,Stage::Rotate};
    if(m.mode==Spin) {
        if(t<=5)return {&spin_st,float(t),Stage::Rotate,0,true};
        if(t>=25)return {&spin_end,float(t-25),Stage::Rotate,0,true};
        return {&spin_jump,float(t-5),Stage::Rotate,0,true};
    }
    if(!cold(m.form))return {};
    if(m.mode==Belly) {
        if(m.leap || m.heldJump)return m.drift>=0?Pose{&P_slip_jump,float(m.burst),Stage::SlideAir}:
                                                    Pose{&P_slip_jump2,float(m.burst),Stage::SlideAir};
        return {&P_slip,float(t%28),Stage::Slide};
    }
    // Retain the game's stride and vertical motion under the cast.
    // Ice wears the original player's rig. Keep Gold's native arm
    // animation and its own restart clock through running and jumps.
    if(anim==AnimId::cFireAt && m.form==Ice)return {};
    if(anim==AnimId::cFireAt)
        return {inAir?&fire_at2:&fire_at,at*1.25f,Stage::Shot,0,true,true};
    if(anim==AnimId::cSwimFireAt) {
        if(m.mode==Paddle) {
            // Match the extension to Gold’s release frame.
            const float time=at+3.6f;
            return {&swim_fire_at2,time,Stage::WaterShot,poses::castPitch(time,m.tilt),true};
        }
        return {&swim_fire_at,at*1.25f,Stage::WaterShot,0,true,true};
    }
    if(m.form!=Penguin)return {};
    if(m.mode==Paddle) {
        if(m.burst>17)return {&P_paddle_1,float(36-m.burst),Stage::Stroke,m.tilt};
        if(m.burst)return {&P_paddle_2,float(18-m.burst),Stage::Stroke,m.tilt};
        return {&P_swim,m.stroke,Stage::Swimmer,m.tilt};
    }
    switch(anim) {
    case AnimId::cSlip:return {&P_slip,float(step%28),Stage::Slide};
    case AnimId::cSlipToStoop:return {&P_slip_to_stoop,at,Stage::Crouch};
    case AnimId::cWsld:return {&P_wsld,0,Stage::Climb};
    case AnimId::cStoop:return {&P_stoop,float(step%90),Stage::Crouch};
    case AnimId::cStoopStart:return {&P_stoop_start,at,Stage::Crouch};
    case AnimId::cHipat:return {&P_hipat,at,Stage::Hips};
    case AnimId::cHipsr:return {&P_hipsr,at,Stage::Hips};
    case AnimId::cHiped:return {&P_hiped,at,Stage::Hips};
    case AnimId::cHipToStoop:return {&P_hip_to_stoop,at,Stage::Crouch};
    case AnimId::cTurn:return {&P_turn,at,Stage::TurnBack};
    case AnimId::cTurned:return {&P_turned,at,Stage::TurnBack};
    case AnimId::cWalk:case AnimId::cRun:return {&P_run,m.walk,Stage::Travel};
    case AnimId::cB_Dash:return {&P_b_dash,m.walk,Stage::Travel};
    case AnimId::cB_Dash_2:case AnimId::cB_Dash_3:return {&P_b_dash2,m.walk,Stage::Travel};
    case AnimId::cJump:case AnimId::cJump2:case AnimId::cJumped:return {&P_jump,at,Stage::Jump};
    case AnimId::cS_Jump:return {&P_Sjump,at,Stage::Jump};
    case AnimId::cS_Jump2:return {&P_Sjump2,at,Stage::Jump};
    case AnimId::cS_Jumped:return {&P_Sjumped,at,Stage::Jump};
    case AnimId::cWait:case AnimId::cWait_R:case AnimId::cWait_L:return {&P_wait,float(step%160),Stage::Idle};
    case AnimId::cStarRoll:return {&P_star_roll,float(step%10),Stage::Jump};
    case AnimId::cTreeClimb:return {&P_tree_climb,float(step%20),Stage::Climb};
    case AnimId::cTreeStart:return {&P_tree_start,at,Stage::Climb};
    case AnimId::cTreeWait:return {&P_tree_wait,float(step%75),Stage::Climb};
    case AnimId::cTreePose:return {&P_tree_pose,at,Stage::Climb};
    case AnimId::cCarryWalk:return {&P_carry_walk,m.walk,Stage::Shell};
    case AnimId::cCarryWait:return {&P_carry_wait,float(step%159),Stage::Shell};
    case AnimId::cCarryWait_L:return {&P_carry_waitL,float(step%160),Stage::Shell};
    case AnimId::cCarryWait_R:return {&P_carry_waitR,float(step%160),Stage::Shell};
    case AnimId::cCarryThrow:return {&P_carry_throw,at,Stage::Shell};
    default:return {};
    }
}
inline void pose(const Moves& m,MarioModel& rig,SkeletalModelWrapper& dst,const Pose& p) {
    if(!p.clip && !m.turn)return;
    const auto* clip=p.clip?p.clip:&poses::spin_st;
    poses::Sample samp(*clip,p.time);
    const int angle=p.pitch?p.pitch:p.stage==Stage::Pipe?0:int(m.turn);
    float sn=0,cs=1;
    if(angle) {
        float r=angle*.00009587379924f;
        sn=sinf(r);cs=sinf(r+1.5707963268f);
    }
    const bool mini=rig.curPowerupId==Powerup::cSmall || rig.curPowerupId==Powerup::cMini;
    for(int j=p.upper?7:0;j<(p.clip?15:1);++j) {
        int bone=rig.boneIdxs[7+j];
        if(bone<0 || bone>=22)continue;
        Mtx34 mat;
        dst.getBoneLocalTransformMatrix(mat,bone);
        if(p.clip) {
            samp.rotate(j,mat);
            if(!j) {
                float mag=mini?.68f:p.clip==&poses::P_goal_puton_cap?2.f:1.f;
                for(int r=0;r<3;++r)mat.rows[r][3]=samp.root(r)*mag/1024.f;
                if(p.stage==Stage::WaterShot && m.mode==Paddle) {
                    mat.rows[1][3]=8.f;
                    mat.rows[2][3]=-.9f;
                } else if(p.common && m.form==Penguin)mat.rows[1][3]-=3.06f;
                if(rig.isLuigi && !mini)mat.rows[1][3]+=m.form==Penguin?.75f:1.66f;
            }
            if(p.stage==Stage::Low && m.form==Propeller) {
                // The lip is 32 units high. Tuck the tilted helmet into
                // the crouch without shrinking the blades or the stride.
                float crouch=p.clip==&poses::PL_low_walk_start?ice::clamp(p.time/15.f,0,1):1.f;
                if(!j) {
                    mat.rows[1][3]-=crouch*(rig.isLuigi?2.4f:.75f);
                    // Finish the bend just outside the rim, then walk in.
                    mat.rows[2][3]-=p.tuck;
                }
                if(j==14)mat.rows[1][3]+=crouch*1.85f;
            }
        }
        if(!j && angle) {
            int i=p.pitch?1:0;
            for(int k=0;k<(p.pitch?3:4);++k) {
                float a=mat.rows[i][k],b=mat.rows[2][k];
                mat.rows[i][k]=a*cs+b*sn;
                mat.rows[2][k]=b*cs-a*sn;
            }
        }
        dst.setBoneLocalTransformMatrix(bone,mat);
        if(j>=8 && j<14)dst.setBoneLocalTransformScale(bone,Vec3f(samp.scale(j-8,0),samp.scale(j-8,1),samp.scale(j-8,2)));
    }
}
}
