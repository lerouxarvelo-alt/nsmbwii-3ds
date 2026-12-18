#pragma once
#include "PickerLayout.hpp"
#include "Input.hpp"
namespace picker_ui {
static State panel;
static void frame(PlayerObject* p,bool enabled,bool blocked){
    auto* s=reinterpret_cast<volatile u8*>(0x006a355c);
    const bool transition=p->powerup!=p->targetPowerup||p->isChangeActive;
    bool unsafe=p->isStatus(PlayerStatus::cPendingDelete)||p->isStatus(PlayerStatus::cStunned)||
        p->isStatus(PlayerStatus::cStone)||p->isStatus(PlayerStatus::cDisableStateChange);
    panel.poll(enabled&&!blocked&&(!unsafe||transition),s[0],*reinterpret_cast<volatile s16*>(s+10),
               *reinterpret_cast<volatile s16*>(s+12),false,false);
    auto* rig=p->modelMgr.model;
    const int pick=panel.consume(rig&&!transition&&!p->isCarry()&&
        (rig->curPowerupId!=Powerup::cMega||p->powerup==Powerup::cMega));
    if(!pick)return;
    if(pick==9){
        reinterpret_cast<void(*)(PlayerObject*,int,int)>(0x0027bf4c)(p,0,600);
        return;
    }
    const u8 table[]={0,2,6,1,3,5,4,7};
    if(pick<1||pick>8)return;
    auto target=Powerup(table[pick-1]);
    if(target==p->powerup)return;
    if(target==Powerup::cMega&&!rig->models[4])return;
    auto request=reinterpret_cast<bool(*)(PlayerObject*,Powerup)>(0x00267b68);
    if(p->powerup==Powerup::cMega&&target!=Powerup::cSmall&&
        target!=Powerup::cSuper&&target!=Powerup::cMini){
        if(request(p,Powerup::cSuper)){panel.selected=pick;panel.age=0;}
    }else request(p,target);
}
static void paint(m2d::EmbedLayoutBase_c* layout,bool enabled){
    picker_layout::show(layout,enabled,panel.open);
}
}
