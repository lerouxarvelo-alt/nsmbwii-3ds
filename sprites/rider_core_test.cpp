#include <cassert>
#include <cstdio>
#include <initializer_list>
#include "rider_fixture.hpp"
#include "WiiRider.hpp"
#include "WiiFruit.hpp"
using namespace riding;
struct Field {
    int grabs=0,swallows=0,discards=0,impacts=0;
    unsigned calls[unsigned(Cue::Count)]={};
    float stop=9999,px=800;
    Food food=Food::None;
    bool enemy=false;
    bool wall(float x,float)const{return x>stop;}
    bool floor(float,float bottom,float top)const{return bottom<=0 && top>=0;}
    bool lost(float,float y,float)const{return y<-160;}
    ShellLaunch toss{};
    bool nativeShell=false;
    bool releaseShell(const ice::Target& t,const ShellLaunch& flight){
        assert(t.id==42 && enemy);
        toss=flight;
        if(nativeShell)enemy=false;
        return nativeShell;
    }
    bool strike(const ice::Box& b,int id){
        if(id==42 && b.x>=150){++impacts;return true;}
        return false;
    }
    Food take(const ice::Box& test,ice::Target& out){
        ice::Box box{px,0,6,18};
        if(food==Food::None || enemy || !test.touches(box))return Food::None;
        out={42,ice::Kind::Walk,box};
        ++grabs;enemy=true;
        return food;
    }
    bool alive(int id){return id==42&&enemy;}
    void remove(const ice::Target&,bool reward){
        assert(enemy);enemy=false;
        if(reward)++swallows;else ++discards;
    }
    void play(Cue id,float,float){++calls[unsigned(id)];}
};
int main(){
    for(auto& s:spawns) {
        assert(eligible(s.key));
        assert(block(s.key,s.area,16*s.x+8,-16*(s.y+1)));
        assert(!block(0,s.area,16*s.x+8,-16*(s.y+1)));
        assert(!block(s.key,s.area,16*s.x+24,-16*(s.y+1)));
        assert(!block(s.key,s.area+1,16*s.x+8,-16*(s.y+1)));
    }
    static_assert(unsigned(berryPrize(Diet::Small))==8,"Mushroom");
    static_assert(unsigned(berryPrize(Diet::Super))==9,"Fire");
    static_assert(unsigned(berryPrize(Diet::Fire))==14,"Ice");
    static_assert(unsigned(berryPrize(Diet::Ice))==21,"Propeller");
    static_assert(unsigned(berryPrize(Diet::Full))==7,"1-Up");
    struct NumberHUD {
        unsigned seen=0;
        void show(const Vec3f& position,unsigned icon,int player,bool pin) {
            assert(position.y==40 && player==0 && !pin);
            assert(icon==8+seen%5);
            ++seen;
        }
        void addScore(...) = delete;
    } hud;
    const Vec3f head(0,40,0);
    showBerry(&hud,head,8,0);
    showBerry(&hud,head,8,6);
    assert(!hud.seen);
    FruitBook fruit{};
    assert(!fruit.available(0) && fruit.available(0x0103));
    assert(!fruit.alive(-1) && !fruit.alive(4));
    for(unsigned i=0;i<FruitBook::count;++i) {
        auto& q=berries[i];
        ice::Box sensor{float(q.x),-float(q.y),5,10};
        ice::Target target;
        assert(!fruit.find(q.key,q.area+1,sensor,target));
        assert(fruit.find(q.key,q.area,sensor,target));
        assert(fruit.alive(target.id));
        const auto number=fruit.eat(target.id);
        assert(number==i%5+1);
        showBerry(&hud,head,8,number);
        showBerry(&hud,head,8,fruit.eat(target.id));
        assert(hud.seen==i+1);
        assert(!fruit.eat(target.id) && !fruit.alive(target.id));
        assert(!fruit.find(q.key,q.area,sensor,target));
    }
    // A successful tongue catch closes on frame 10. The actor must
    // stay reserved until its own swallow frame, even after disappearing.
    for(Food food:{Food::Swallow,Food::Fruit})for(bool low:{false,true}) {
        Field field;
        field.food=food;
        field.px=148;
        Rider mount{};
        mount.board(100,0,1);
        Input input{};
        input.x=100;input.face=1;input.floor=true;
        input.duck=low;input.lick=true;
        const int commit=food==Food::Fruit?44:27;
        bool closed=false;
        for(int tick=0;tick<65;++tick) {
            mount.advance(field,input);
            input.lick=false;
            if(mount.mouth!=Mouth::Take && !mount.pose.cheek)continue;
            assert(mount.pose.track==(low?RSeat_successB:Reat_successB));
            if(mount.pose.phase>=10) {
                closed=true;
                assert(mount.pose.cheek && !mount.visible);
            }
            bool eaten=mount.pose.phase>=commit;
            assert(field.swallows==int(eaten) && mount.cargo!=eaten);
            assert(field.calls[unsigned(Cue::Gulp)]==unsigned(eaten));
        }
        assert(closed && field.grabs==1 && field.swallows==1);
        assert(mount.mouth==Mouth::Idle && !field.discards);
    }
    Field w;
    Rider r{};
    Input in{};in.x=100;in.y=16;in.face=1;in.floor=true;
    r.hatch(100,0,1);
    for(int i=0;i<49;i++)r.advance(w,in);
    assert(r.state==Phase::Hatching);
    in.dy=-1.5f;
    for(int i=0;i<12;i++){
        auto out=r.advance(w,in);
        if(i==11)assert(out.snap && out.y==0 && out.x==100 && r.mounted());
    }
    in.y=0;in.dy=0;
    for(int i=0;i<20;i++)r.advance(w,in);
    assert(r.pose.track==Rwait);
    in.dx=1;
    r.advance(w,in);
    assert(r.pose.track==Rrun);
    in.dx=0;
    auto lick=[&](int ticks){
        in.lick=true;
        while(ticks--){r.advance(w,in);in.lick=false;}
    };
    w.food=Food::Swallow;
    w.px=148;
    w.stop=130;
    lick(30);
    assert(w.grabs==0 && r.mouth==Mouth::Idle);
    w.stop=9999;
    lick(35);
    assert(w.grabs==1 && w.swallows==1 && !r.cargo);
    w.px=167;
    w.food=Food::Hold;
    in.duck=true;
    lick(38);
    assert(r.mouth==Mouth::Loaded && !r.visible && r.cargo && r.pose.cheek);
    lick(35);
    assert(!r.cargo && w.impacts==1 && w.discards==1);
    in.duck=false;
    w.nativeShell=true;
    w.px=150;
    lick(32);
    assert(r.mouth==Mouth::Loaded && r.cargo);
    in.off=true;
    assert(r.advance(w,in).off && !r.mounted());
    assert(r.cargo && r.mouth==Mouth::Loaded && !r.visible && r.pose.cheek);
    in.off=false;
    r.board(in.x,in.y,in.face);
    assert(r.cargo && r.mouth==Mouth::Loaded && r.pose.cheek);
    in.dx=2.f;
    lick(7);
    assert(r.mouth==Mouth::Spit && r.cargo && !r.visible);
    r.advance(w,in);
    assert(!r.cargo && !r.flightLife && !w.enemy);
    assert(w.toss.vx==3.2f && w.toss.vy==1.4f && w.toss.grace==16);
    assert(w.toss.x>112 && w.toss.y>6 && w.toss.dir==1);
    for(int i=0;i<20;i++)r.advance(w,in);
    assert(w.impacts==1 && w.discards==1 && w.swallows==1);
    in.dx=0;
    in.floor=false;in.jump=true;in.dy=1.f;
    for(int i=0;i<9;++i)assert(!r.advance(w,in).boost);
    for(float dy:{-.1f,-1.f,-2.f,-2.11f}) {
        in.dy=dy;
        assert(!r.advance(w,in).boost);
    }
    // First active beat starts on the following tick. Validate the exact
    // downward, slowing, ascending and exhausted phases.
    in.dy=-2.45f;
    float displacement=0;
    for(unsigned i=0;i<80;++i) {
        float start=in.dy;
        auto out=r.advance(w,in);
        if(start>2.4f){assert(!out.boost);break;}
        assert(out.boost);
        assert(ice::absval(out.dy-start-(start<=-1?.2f:.07f))<.0001f);
        displacement+=out.dy;
        in.dy=out.dy;
    }
    assert(in.dy>2.4f && in.dy<2.48f && displacement>14.f && displacement<40.f);
    assert(w.calls[unsigned(Cue::Flutter)]==1);
    in.dy=-3;
    in.jump=false;r.advance(w,in);in.jump=true;
    for(int i=0;i<30;++i)assert(!r.advance(w,in).boost);
    in.floor=true;r.advance(w,in);
    in.floor=false;
    assert(!r.advance(w,in).boost);
    assert(r.advance(w,in).boost);
    in.roof=true;assert(!r.advance(w,in).boost);
    in.roof=false;in.floor=true;in.off=true;
    auto leave=r.advance(w,in);
    assert(!r.mounted() && leave.off && leave.dy==2.85f && w.calls[unsigned(Cue::GroundOff)]==2);
    in.off=false;in.y=16;
    for(int i=0;i<22;i++)r.advance(w,in);
    assert(r.mounted());
    in.damage=true;auto hit=r.advance(w,in);
    assert(hit.off && r.state==Phase::RunAway);
    in.damage=false;
    r.dismiss(w);assert(!r.active());
    r.board(100,0,-1);in.face=-1;in.y=0;w.px=55;lick(31);assert(r.mouth==Mouth::Loaded);
    w.enemy=false;
    r.advance(w,in);
    assert(!r.cargo && r.mouth==Mouth::Idle);
    in.floor=false;in.off=true;
    assert(r.advance(w,in).dy==3.728f);
    assert(w.calls[unsigned(Cue::Off)]==1);
    r.board(100,0,-1);in.off=false;
    in.water=true;
    assert(r.advance(w,in).off && !r.mounted());
    std::puts("Egg locations, berry progress, prize table, board, run, tongue, wall, swallow, carry, spit, flutter, release, remount, damage and invalid actor tests passed.");
}
