#pragma once
#include "AtlasCanvas.hpp"
#include "Roll.hpp"
namespace roll {
#include "CreditData.hpp"
static Timeline<sizeof(letters)/sizeof(letters[0])> play;
static AtlasCanvas<16,320,atlas> canvas;
static Avatar avatar;
static float lastY,drawZ;
static bool running,leaving;
static unsigned done,prompt;
#if TWIN_COMPANIONS
#include "Partners.hpp"
#endif

static void clear(){
    canvas.close();
#if TWIN_COMPANIONS
    leavePartners();
#endif
    running=leaving=false;
    done=prompt=0;
    avatar.reset();
}
static void kick(PlayerObject* p,const Impact& v){
    if(v.index<0)return;
    Vec3f point(v.x,v.y,p->position.z);
    playSfx(v.coins?SE_O_Coin_GET:SE_O_Block_BREAK,point,false);
    if(v.coins)spawnEffect(BR_Oj_CoinTwinkl,point);
    else spawnEffect(BR_Mr_LandSmokeStar_2,point);
    campaign::staff::count=play.total;
    campaign::staff::score[campaign::staff::local]=play.total;
    if(auto* ps=campaign::players())ps->curCoinCount=play.total%100;
    campaign::trace("letter",v.index,v.coins,v.direction,play.total);
}
static void tick(PlayerObject* p){
    if(!campaign::wii||!campaign::staff::active||campaign::levelKey()!=0x012a||leaving)return;
    if(!running){
        running=true;
        drawZ=p->position.z;
        avatar.reset();
        lastY=p->position.y;
        play.start(letters,duration,totalRows,campaign::journal.seq);
#if TWIN_COMPANIONS
        beginPartners();
#endif
        if(auto* ps=campaign::players())ps->curCoinCount=0;
        campaign::trace("staff roll",duration,totalRows);
    }
    if(done){
        if(done>1){--done;return;}
        auto* area=BsArea::instance;
        if(area&&area->pauseState==BsArea::PauseType::NONE){
            leaving=true;
            campaign::trace("credits leave",play.frames,play.total);
            area->exitLevel();
        }
        return;
    }
    play.tick();
    auto pad=campaign::poll();
    if(play.frames>60&&pad.tap&&pad.x>=201&&pad.x<316&&pad.y>=184&&pad.y<238){
        prompt=1;
    }
    if(play.frames>=duration||prompt){
        campaign::staff::complete=true;
        done=prompt?2:144;
        if(!prompt)playSfx(SE_O_StarCoin_COMPLETE,p->position,false);
        return;
    }
    Body body{p->position.x,p->position.y,p->height,p->speed.y,
              p->isStatus(PlayerStatus::cHipAttackFall),false,lastY};
    auto hit=play.interact(body,avatar);
    if(hit.index>=0)kick(p,hit);
    if(body.y<-512&&body.y>-527)body.y=-512;
    p->position.y=lastY=body.y;
    p->speed.y=body.vy;
    if(body.landed)p->onNowBgCross(BgCross::cFoot);
#if TWIN_COMPANIONS
    stepPartners(p);
#endif
#ifdef TWIN_DEBUG
    if(play.frames%120==0)campaign::trace("credits",play.frames,avatar.stand,int(-p->position.y),play.total);
#endif
}
static void draw(){
    if(!running||leaving||!campaign::staff::active||!canvas.begin())return;
    float depth=drawZ-6;
    for(int i=play.begin;i<play.end;++i){
        auto& c=play.cells[i];if(c.open())continue;
        auto& g=letters[i];
        if(g.style)canvas.color(.55f,.91f,1.f);
        else canvas.color(1.f,.77f,.51f);
        float dy=c.shake?.17f*c.shake*(9-c.shake):0;
        float y=play.y(i)+dy;
        if(y<play.floor-7)continue;
        canvas.tile(g.glyph,play.x(i),y,depth,13.55f,13.55f);
    }
    for(auto& q:play.bursts){
        if(!q.age)continue;
        float f=q.age/26.f;
        if(q.kind){
            canvas.color(1.f,1.f,1.f,1-f*f);
            int w=((q.age/3)%4);
            canvas.tile(91,q.x,q.y+142.f*f*(1-f)+5,drawZ+7,2+5*(w<2?w:4-w),15);
        }else{
            canvas.color(.96f,.69f,.33f,1-f);
            for(int i=0;i<4;++i){
                float x=q.x+(i%2?1:-1)*(4+f*(i<2?20:33));
                canvas.tile(0,x,q.y+f*((i<2?72:123)-167*f),drawZ+3,5,6);
            }
        }
    }
    canvas.finish();
#if TWIN_COMPANIONS
    drawPartners();
#endif
}
} // namespace roll
