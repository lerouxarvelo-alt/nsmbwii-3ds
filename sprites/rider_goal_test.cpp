#include <cassert>
#include <initializer_list>
#include <cstdio>
#include "rider_fixture.hpp"
enum class AnimId : short {
    cInvalid=-1,cWait,cWalk,cRun,cB_Dash,cGoalStart=0x43,cGoalWait,
    cGoalPoleDown,cGoalPose,cGoalJump,cGoalJumpEd,cGoalDemo,cStamp=0x5c,cGoalDemoTail=0x8c
};
#include "WiiRiderGoal.hpp"
using namespace riding;
int main() {
    for(auto cap:{AnimId::cGoalDemo,AnimId::cGoalDemoTail}) {
        Rider mount{};
        mount.board(8,128,1);
        MarioModel rig;
        SkeletalModelWrapper body{};
        Goal goal{};
        goal.step(mount,AnimId::cRun,8,128,1);
        assert(goal.active() && mount.pose.track==Rtree_start);
        for(int t=0;t<35;++t){
            goal.step(mount,AnimId::cGoalPoleDown,8,128-3*t,1);
            assert(mount.pose.track==Rtree_wait && mount.y==128-3*t);
        }
        goal.step(mount,AnimId::cGoalPose,8,24,-1);
        assert(mount.dir==-1 && mount.pose.track==Rtree_pose);
        goal.step(mount,AnimId::cGoalJump,18,45,1);
        assert(mount.pose.track==Rgoal_jump);
        goal.step(mount,AnimId::cGoalJumpEd,52,0,1);
        assert(mount.pose.track==Rgoal_jump_ed);
        goal.step(mount,AnimId::cStamp,52,0,1);
        assert(mount.pose.track==Rstamp);
        goal.step(mount,AnimId::cWalk,57,0,1);
        assert(mount.mounted() && mount.pose.track==Rrun);
        for(int i=0;i<165;++i) {
            goal.step(mount,cap,64,0,1);
            assert(mount.pose.track==Rgoal_puton_cap && mount.mounted());
            mount.pose.applyRider(rig,body);
        }
        Mtx34 m{},turn{};
        m.rows[0][0]=m.rows[1][1]=m.rows[2][2]=1;
        turn.rows[0][2]=-1;turn.rows[1][1]=turn.rows[2][0]=1;
        turn.rows[0][3]=12;
        assert(goal.anchor(turn,m));
        assert(m.rows[0][2]==-1 && m.rows[0][3]==12);
        turn.rows[0][3]=1000;
        assert(!goal.anchor(turn,m) && m.rows[0][3]==12);
        turn.rows[0][3]=12;
        for(unsigned i=0;i<90;++i) {
            goal.step(mount,AnimId::cRun,65+i,0,1);
            assert(!mount.mounted() && mount.active() && goal.leaving());
            assert(!goal.anchor(turn,m));
            assert(mount.x==64 && mount.y==0);
            assert(mount.pose.track==(i<4?get_down:gorl_wait));
            assert(goal.hopping()==(i<20));
            goal.hop(rig,body);
        }
        goal={};
        assert(!goal.active() && !goal.hopping());
    }
    std::puts("Mounted flag catch, slide, release, landing, celebration and departure passed.");
}
