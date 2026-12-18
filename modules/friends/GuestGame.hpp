#pragma once
// A guest is live for just one entry into an already-cleared course.
// The visit survives a pipe. Models and pointers are local to a room.
#if TWIN_BOLT_MUSHROOMS
#include "GuestFloor.hpp"
#endif
namespace guest {
#if TWIN_BOLT_MUSHROOMS
static void landOnCaps(guest_support::Floor& feet){
    if(wii_bolts::scene.active){
        for(auto& b:wii_bolts::scene.bodies){
            if(!b.owner)continue;
            const auto& now=b.owner->position;
            const float then=b.owner->lastPosition.y;
            feet.line(now.x,then,now.y,48.f,14.f*.55557023f,14.f*.83146961f);
            if(b.screw.line)feet.line(now.x,then+16,now.y+16,16.f);
        }
    }
#if TWIN_CAPS
    if(wii_caps::scene.active)for(const auto& b:wii_caps::scene.bodies){
        if(!b.site)continue;
        const auto& m=*b.site;
        float h=-float(m.y);
        feet.line(m.x,h,h,m.half(),m.shoulder(),m.shoulder());
    }
#endif
}
#endif
using campaign::friends::visit;
#include "GuestPoses.inc"
static bool selected(){
    return campaign::returning&&visit.key&&visit.key==campaign::levelKey()&&!visit.rewardRoom;
}
static void fetch(ResourceMgr* mgr){
    if(selected()){
        auto& a=rescue::RescueToad;
        rescue::ItemModel::load(mgr,a.name,a.path);
    }
}
struct Guest {
    float x,y,vx,vy,z;
    unsigned age,invulnerable,throwing,finishTicks,helpTicks;
    bool visible,ground,arrived;
    const campaign::friends::StopInfo* block()const{
        if(!selected())return nullptr;
        auto* s=campaign::friends::site(visit.key);
        auto* info=StageInfo::instance();
        return s&&info&&s->area==info->area?s:nullptr;
    }
    void clear(){
        *this={};
        partner::clear();
    }
    void sound(unsigned id)const{
        playSfx(id,Vec3f(x,y,z),false);
    }
    bool release(const Vec3f& pos){
        auto* s=block();
        if(!s||!visit.active()||visit.found||pos.x!=s->x||pos.y!=-float(s->depth))return false;
        visit.found=true;
        visible=true;age=0;
        x=pos.x;y=pos.y+16.f;z=game.z;
        vx=marker.x<x?-.88f:.88f;
        vy=3.65f;invulnerable=38;
        spawnEffect(BR_Mr_LandSmokeStar_2,Vec3f(x,y,z));
#if TWIN_AMBIENT
        sound(wii_ambient::ToadFound);
#else
        sound(0x010002d8);
#endif
        campaign::trace("help block",visit.key,s->area,s->x,s->depth);
        return true;
    }
    bool direct(PlayerKey* keys,PlayerObject* p){
        if(!selected()||!visit.active()||!visible)return false;
        if(!visit.carried&&!partner::pose.active&&partner::request(keys)&&age>5
           &&!sim.motion.active&&absval(p->position.x-x)<22&&
           y-p->position.y<p->height+9&&p->position.y-y<22){
#if TWIN_MOUNT
            if(riding::mount.mounted())return false;
#endif
            visit.carried=true;
            vx=vy=0;ground=false;throwing=0;
            partner::begin(p,x,y);
            campaign::trace("carried",visit.key,int(x),int(-y));
        }
        if(!partner::pose.active)return false;
        partner::mask(keys);
        return true;
    }
    void lost(){
        if(visit.lost)return;
        visit.lost=true;visit.carried=false;
        partner::clear();
        spawnEffect(BR_Mr_LandSmokeStar_2,Vec3f(x,y,z));
        campaign::trace("toad lost",visit.key);
    }
    void physical(PlayerObject* p){
        if(invulnerable)--invulnerable;
        ice::Box b{x,y,6.f,visit.small?11.f:17.f};
        if(!visit.carried){
            float water=0;
            bool wet=game.water(b,water)&&y<water;
            vy=ice::maxf(wet?-.62f:-4.5f,vy-(wet?.047f:.2f));
            if(ice::Sim::wall(game,b,vx))vx=-vx*.54f;
#if TWIN_BOLT_MUSHROOMS
            float oldX=x;
            bool seated=ground;
#endif
            b.x=x+=vx;
            ground=false;
            if(vy>0&&ice::Sim::ceiling(game,b,vy))vy=-.24f;
            float drop=absval(vy),sign=vy>0?1.f:-1.f;
            while(drop>.001f){
                float amount=sign*ice::minf(1,drop);
                if(amount<0&&ice::Sim::floorAt(game,b,amount)){vy=0;ground=true;break;}
                drop-=absval(amount);
                b.y+=amount;
            }
#if TWIN_BOLT_MUSHROOMS
            if(visit.key==wii_bolts::key && vy<=0 && p->layer==0){
                guest_support::Floor feet{oldX,y,x,b.y,seated,ground};
                landOnCaps(feet);
                if(feet.contact){b.y=feet.height;ground=true;vy=0;}
            }
#endif
            if(ground){
                vx*=.60f;
                if(absval(vx)<.1f)vx=0;
                throwing=0;
            }else if(throwing)--throwing;
            y=b.y;
            if(y<p->position.y-245.f||absval(x-p->position.x)>518.f){lost();return;}
        }
        if(game.hostileLiquid(b)){lost();return;}
        if(invulnerable)return;
        ice::Target foe{};
        if(!game.target(b,foe))return;
        if(!visit.carried&&vy<=0&&y>=foe.body.top()-6.f&&foe.kind==ice::Kind::Walk){
            game.defeat(foe);vy=3.5f;
            return;
        }
        bool small=visit.small;
        if(!visit.damage())return;
        invulnerable=135;
        if(small)partner::clear();
        spawnEffect(BR_Cm_Hit,Vec3f(x,y+8,z));
        sound(0x010003fc);
        campaign::trace("toad hit",visit.key,visit.lost,foe.id);
    }
    void tick(PlayerObject* p){
        if(!selected()||!visit.active())return;
        z=p->position.z;
        if(!visit.found){
            auto* s=block();
            if(!s||absval(p->position.x-s->x)>201||absval(p->position.y+s->depth)>154)return;
#if TWIN_AMBIENT
            if(helpTicks++%200==0)
                playSfx(wii_ambient::ToadHelp,Vec3f(s->x,-float(s->depth),z),false);
#endif
            return;
        }
        if(visit.carried&&!visible){
            visible=true;
            partner::begin(p,p->position.x,p->position.y+p->height);
            partner::pose.age=41;
        }
        if(!visible)return;
        ++age;
        partner::advance(p);
        if(visit.carried&&partner::position(p,x,y)){
            visit.carried=false;
            throwing=48;
            vx=partner::pose.dir*3.9f+p->speedX*.42f;
            vy=3.2f;
            campaign::trace("toad throw",visit.key,int(x),int(-y));
        }
        physical(p);
    }
    void demo(PlayerObject* p){
        if(!selected()||!visit.carried)return;
        if(!visit.finished&&(p->isStatus(PlayerStatus::cGoalPoleTouched)||
            (CourseTimer::instance()&&(CourseTimer::instance()->state&CourseTimer::TIMER_STATE_GOAL_MAYBE)))){
            auto* clock=CourseTimer::instance();
            if(visit.reach(clock?clock->getTimeLeft():0)){
                finishTicks=0;
                partner::clear();
                campaign::trace("rescue goal",visit.key,visit.remaining,visit.lives(),visit.fireworks());
            }
        }
        if(!visit.finished){
            visible=!p->isStatus(PlayerStatus::cInsideDokan);
            x=p->position.x;y=p->position.y+p->height;return;
        }
        unsigned t=++finishTicks;
        visible=true;
        if(t<=1){x=p->position.x;y=p->position.y+p->height;}
        float f=ice::minf(1,t/31.f);
        x=p->position.x-21.f*f;
        y=p->position.y+(1-f)*(p->height+68.f*f);
        z=p->position.z;
        if(t==24){
#if TWIN_AMBIENT
            sound(wii_ambient::ToadGift);
#endif
            spawnEffect(BR_Oj_CoinTwinkl,Vec3f(x,y+15,z));
        }
        if(t>=32&&t<32+unsigned(visit.lives())*17&&(t-32)%17==0)sound(SE_SYS_1UP);
        if(t>=54&&(t-54)%17==0){
            unsigned i=(t-54)/17;
            if(i<visit.fireworks()){
                static const short dx[]={38,-80,98,-12,-103,115,66,-48,1};
                static const short dy[]={118,81,97,141,120,66,137,95,105};
                auto* view=BgScrollMgr::instance();
                float cx=view?view->screenCenterX:x;
                float cy=view?view->screenCenterY:y+78;
                Vec3f pos(cx+dx[i],cy+dy[i]-79,z-22);
                spawnEffect(BR_Oj_GoalFireworks_y+i%4,pos);
                playSfx(i+1==visit.fireworks()?SE_O_Goal_FIREWORKS_FINISH:SE_O_Goal_FIREWORKS,pos,false);
            }
        }
    }
    void draw(){
        if(!selected()||!visit.found||!visible||visit.lost||!Renderer::instance())return;
        if(!visit.finished&&!visit.carried&&invulnerable>38&&(invulnerable&4))return;
        if(!visit.finished&&absval(marker.x-x)>272)return;
        auto& model=rescue::gameplay;
        model.bones=visit.finished?cheer[(finishTicks/3)%18]:
               visit.carried?held[(age/4)%12]:throwing?turn[(age/2)%16]:
               age<30?rescue::toadHop[age]:invulnerable>38?crouch[(age/9)%10]:idle[(age/8)%16];
        const short* turnPose=nullptr;
#if TWIN_BOLT_MUSHROOMS
        short joint[12]{};
        if(visit.carried && wii_bolts::scene.turning && moves.turn){
            // One turn has eight 45-degree phases. Use the same signed
            // rotation as the carrying player's root, in model units.
            static constexpr short sine[]={0,2896,4096,2896,0,-2896,-4096,-2896};
            unsigned i=(unsigned(moves.turn)>>13)&7;
            joint[0]=joint[10]=sine[(i+2)&7];
            joint[2]=sine[i];joint[8]=-joint[2];joint[5]=4096;
            turnPose=joint;
        }
#endif
        rescue::present(model.toad,rescue::RescueToad,x,y,z+12,turnPose,visit.small?.62f:1.f);
        model.queued=true;
    }
};
static Guest passenger;
}
