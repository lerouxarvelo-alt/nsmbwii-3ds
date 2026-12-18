#pragma once
// Four sets of 32 poses. Draw the three absent players as animated partners.
// Render buffers are private to the staff course.
#include "Cast.inc"
static AtlasCanvas<32,8,partyAtlas,512> friendsCanvas;
struct Buddy {
    Avatar track;
    float x,y,vx,vy;
    int actor,side,throwing,cheer,pose,rest;
    void reset(int which,int id){
        *this={};
        track.reset();actor=which;
        x=(id==0?420:id==1?349:548);y=-512.f;
        side=id<2?1:-1;
    }
    bool near(float u,float v)const{
        return !throwing&&ice::absval(x-u)<=23&&ice::absval(y-v)<22;
    }
};
static Buddy others[3];
static int held=-1;
static void beginPartners(){
    for(int i=0;i<3;++i)others[i].reset(i==0?1-int(campaign::staff::local):i+1,i);
    held=-1;
    partner::clear();
}
static void leavePartners(){
    held=-1;
    partner::clear();
    friendsCanvas.close();
}
static bool lift(PlayerKey* keys,PlayerObject* p){
    if(campaign::staff::active&&running&&!done){
        if(held<0&&!partner::pose.active&&partner::request(keys)){
            for(int i=0;i<3;++i){
                Buddy& b=others[i];
                if(!b.near(p->position.x,p->position.y))continue;
                held=i;
                b.vx=b.vy=0;
                b.track.reset();
                partner::begin(p,b.x,b.y);
                campaign::trace("partner lift",b.actor,int(b.x),int(-b.y));
                break;
            }
        }
        if(partner::pose.active){partner::mask(keys);return true;}
    }
    return false;
}
static void stepPartners(PlayerObject* p){
    partner::advance(p);
    const int t=play.frames;
    for(int i=0;i<3;++i){
        auto& b=others[i];
        const int beat=(t+18*i)%120;
        if(i==held){
            b.side=partner::pose.dir;
            if(!partner::position(p,b.x,b.y)){
                b.pose=12+((t/6)&3);
                continue;
            }
            held=-1;b.throwing=50;b.rest=0;
            b.vx=partner::pose.dir*4.35f+p->speedX*.32f;b.vy=3.1f;
            campaign::trace("partner throw",b.actor,int(b.x),int(-b.y));
        }
        bool floor=b.track.stand>=0||b.y<=-511.99f;
        // A controlled character can throw a companion into the underside
        // of a name. An idle guest dances, crouches and occasionally hops.
        if(floor&&!b.throwing){
            b.vx*=.62f;
            if(beat==72&&(t/120+i*2)%3==2){
                b.vy=3.27f;
                b.vx=.65f*b.side;
                b.track.reset();
                floor=false;
            }
            if(b.x<320)b.side=1;
            else if(b.x>594)b.side=-1;
        }
        float last=b.y;
        b.vy=ice::maxf(-4.9f,b.vy-.205f);
        b.y+=b.vy;b.x+=b.vx;
        if(b.x<269||b.x>643){
            b.x=ice::clamp(b.x,269,643);
            b.vx*=-.68f;b.side=b.vx>=0?1:-1;
        }
        if(b.y<-512){b.y=-512;b.vy=0;}
        Body body{b.x,b.y,16,b.vy,b.throwing>0&&b.vy<-.4f,false,last};
        auto hit=play.interact(body,b.track);
        if(hit.index>=0){
            // Report the score to the actor who broke the block.
            play.total-=hit.coins;
            campaign::staff::score[b.actor]+=hit.coins;
            Vec3f point(hit.x,hit.y,p->position.z);
            if(hit.coins){
                playSfx(SE_O_Coin_GET,point,false);
                spawnEffect(BR_Oj_CoinTwinkl,point);b.cheer=28;
            }else playSfx(SE_O_Block_BREAK,point,false);
            if(b.throwing&&body.vy<=0&&hit.direction<0)body.vy=-.65f;
        }
        b.y=body.y;b.vy=body.vy;
        if(body.landed||b.y<=-511.99f){
            if(!floor)b.rest=4;
            b.throwing=0;
        }
        if(b.throwing){
            --b.throwing;
            b.pose=16+((t/4)&3);
        }else if(b.cheer){
            --b.cheer;b.pose=28+((t/6)&3);
        }else if(!body.landed&&b.y>-511.99f){
            b.pose=b.vy>.6f?8:b.vy<-.6f?10:9;
        }else if(b.rest){
            --b.rest;b.pose=11;
        }else if(beat>=42&&beat<72)b.pose=20+(beat-42)/4;
        else if(beat>=97&&beat<107)b.pose=11;
        else b.pose=(t/17)&1;
    }
}
static void drawPartners(){
    if(!friendsCanvas.begin())return;
    friendsCanvas.color();
    for(int i=0;i<3;++i){
        const auto& b=others[i];
        int f=b.pose;
        bool sideways=f<20;
        if(done&&campaign::staff::score[b.actor]==campaign::staff::best())f=28+((done/7)&3);
        float size=b.actor>=2?23.f:24.f;
        float center=b.y+size*14/32;
        friendsCanvas.tile(32*b.actor+f,b.x,center,drawZ+(held==i?12.f:-2.f-i),size,size,0,sideways&&b.side<0);
    }
    friendsCanvas.finish();
}
