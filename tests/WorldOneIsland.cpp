#include <cassert>
#include <cmath>
#include <initializer_list>
#define TWIN_GRASSLAND 1
#include "../modules/camera/Lens.hpp"
#include "../modules/grassland/Flight.hpp"

namespace crossing {
struct Pixel {int x,y;};
struct Patrol {int start,id;};
struct Actor {int x,y,group,cell;bool left,visible;};
static constexpr Pixel waypoints[]={{674,169},{674,138},{746,138},{746,169}};
#include "../modules/grassland/Lookout.hpp"

static void exercise(bool east) {
    Lookout g{};
    Actor actor{};
    g.reset(east);
    Patrol patrol{0,3};
    for(int t=0;t<360;++t) {
        g.tick(actor,patrol,-1,-1);
        assert(actor.x==(east?746:674)&&actor.y==138&&actor.group==3&&actor.visible);
        int pose=g.frame(t);
        assert(pose<8||(pose>=24&&pose<=27));
        assert(g.eye(t)==g.eye(t+180));
        assert((pose>=24)==(t%180>=29&&t%180<40));
    }
    for(int next:{0,1,2,3,2,1,0,3,0}) {
        auto near=waypoints[next];
        int moving=0;
        for(int t=0;t<130;++t) {
            int x=actor.x,y=actor.y;
            g.tick(actor,patrol,near.x,near.y);
            int dx=std::abs(x-actor.x),dy=std::abs(y-actor.y);
            assert(!dx||!dy);
            assert(dx<=3&&dy<=2);
            assert(actor.x>=674&&actor.x<=746&&actor.y>=138&&actor.y<=169);
            assert(actor.cell>=0&&actor.cell<8&&g.frame(t)>=0&&g.frame(t)<32);
            if(dx||dy)++moving;
        }
        assert(moving==27);
        assert(g.here==g.goal&&g.heading==0&&g.elapsed==0);
    }
}
}

static void ship() {
    using namespace fleet_motion;
    for(unsigned t=0;t<32768;++t) {
        auto p=pose(t,false,false);
        assert(p.visible&&p.yaw==((154*t)&65535u));
        assert(p.near==(p.yaw<32768));
        // The builder projects at 0.3 map pixels per field unit.
        assert(.3*std::abs(std::hypot(p.x-2340,p.z+270)-153)<.06);
        assert(p.y>=242.5f&&p.y<=252.5f&&heave(t)==heave(t+120));
        assert(!pose(t,true,false).visible);
    }
    assert(heave(0)==0&&heave(60)==10);
    for(unsigned t=0;t<256;++t) {
        auto s=pose(t,true,true);
        assert(s.visible&&s.near&&s.z==-117);
        assert((t<=100)==(s.x==2340));
        if(t>100)assert(s.x>=pose(t-1,true,true).x);
    }
    assert(!pose(256,true,true).visible);
}

static void camera() {
    framing::Lens l{};
    unsigned t=0;
    auto step=[&](int raised=0,int entry=0){
        l.update(++t,1,1024,256,false,0,false,false,entry,1,raised);
        assert(l.x>=0&&l.y>=0&&l.x+400/l.zoom<=1024.001f&&l.y<=l.low);
        return l.x+200/l.zoom;
    };
    assert(!l.examine(true,1,1,false));
    l.aim(242,169);
    assert(step()==284&&l.y==52);
    for(int dir:{-1,1}) {
        for(int i=0;i<250;++i){assert(l.examine(true,dir,dir,false));step();}
        assert(l.pan.cx==(dir<0?l.west:l.lastCenter));
        assert(l.pan.top==(dir<0?0.f:l.low));
        float prev=l.pan.cx;
        for(unsigned i=1;i<=l.duration;++i) {
            assert(l.examine(false,0,0,false)==(i<l.duration));
            float now=step();
            assert((now-prev)*dir<=.001f);
            prev=now;
        }
        assert(!l.detached()&&l.ax==242&&l.ay==169&&prev==284&&l.y==52);
    }
    for(int i=0;i<210;++i){l.examine(true,1,0,false);step();}
    assert(!l.examine(false,0,0,true));
    assert(step(0,18)==284&&!l.detached());
    l.aim(476,169);
    for(int i=0;i<80;++i)step(1);
    assert(l.y==l.towerTop);
    l.aim(818,169);
    for(int i=0;i<80;++i)step(3);
    assert(l.y==l.flagTop);
    l.reset();
    assert(!l.detached()&&l.region==0);
}

int main(){
    camera();
    ship();
    for(bool side:{false,true})crossing::exercise(side);
}
