#pragma once
// The Gold-only adapter reuses the same flight clock as the extended suit
// adapter. It rotates the native root bone and needs no imported tracks.
#include "SuitCore.hpp"
namespace turn {
static outfit::Moves movement;
static PlayerKey* owner;
static outfit::Contact sample(PlayerObject* p){
    auto state=[p](int id){return p->isStatus(id);};
    auto bg=[p](int id){return p->isNowBgCross(id);};
    bool swim=state(PlayerStatus::cSwim);
    bool stop=host::script(p)||p->isCarry()||p->powerup==Powerup::cMega||
        state(PlayerStatus::cVine)||state(PlayerStatus::cHang)||state(PlayerStatus::cPole)||
        state(PlayerStatus::cStone)||state(PlayerStatus::cStunned)||state(PlayerStatus::cWallSlide)||
        state(PlayerStatus::cHipAttackFall)||state(PlayerStatus::cHipAttackLand)||p->isChangeActive;
    return {bg(BgCross::cFoot),bg(BgCross::cHead),false,false,false,
            swim||bg(BgCross::cWaterTouch)||bg(BgCross::cWaterShallow),swim,stop,
            p->speedX,p->speed.y,p->direction==Direction::cLeft?-1:1};
}
static void clear(){owner=nullptr;movement.reset(outfit::Plain);}
mw_bl(0x001ff354)
void control(PlayerKey* key){
    key->execute();
    if(key!=owner||isPaused)return;
    auto* p=host::player();
    if(!p||key!=&p->key)return;
#if TWIN_BLAST
    if(!host::script(p)&&houses::direct(key,p))return;
#endif
    movement.controls(sample(p),key->buttonsHeld,key->buttonsPressed);
}
static void frame(PlayerObject* p){
    if(owner!=&p->key) {clear();owner=&p->key;}
    const auto contact=sample(p);
    movement.update(contact);
    if(movement.setY)p->speed.y=movement.y;
    if(movement.event==outfit::AirTurn)playSfx(SE_PLY_2NDJUMP,p->position,false);
    movement.event=outfit::Quiet;
}
mw_bl(0x00243e08)
void pose(AnimBlendingCalcRatio* blend,SkeletalModelWrapper* body){
    blend->applyTo(body);
    if(!movement.turn||!body||!body->getModel()||!owner)return;
    auto* p=host::player();
    if(!p||owner!=&p->key||host::script(p))return;
    auto* model=p->modelMgr.model;
    if(!model||&model->blendCalc!=blend||model->curPowerupId==Powerup::cMega)return;
    int root=model->boneIdxs[7];
    if(root<0||root>=body->getBoneCount()||root>=22)return;
    static constexpr short sine[16]={0,12539,23170,30273,32767,30273,23170,12539,
        0,-12539,-23170,-30273,-32767,-30273,-23170,-12539};
    unsigned k=(movement.turn>>12)&15u;
    float s=sine[k]*(1.f/32767),c=sine[(k+4)&15]*(1.f/32767);
    Mtx34 transform;
    body->getBoneLocalTransformMatrix(transform,root);
    for(int i=0;i<3;++i){
        float x=transform.rows[0][i],z=transform.rows[2][i];
        transform.rows[0][i]=c*x+s*z;transform.rows[2][i]=c*z-s*x;
    }
    body->setBoneLocalTransformMatrix(root,transform);
}
}
