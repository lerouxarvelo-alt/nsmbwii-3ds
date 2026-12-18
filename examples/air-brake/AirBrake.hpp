#pragma once
// The shared update skips scripted movement, multiplayer and pause.
namespace brake {
inline void tick(PlayerObject* p){
    if(!(p->key.buttonsHeld&PlayerKey::BUTTON_UP)||p->isCarry()||
       p->isStatus(PlayerStatus::cSwim)||p->isStatus(PlayerStatus::cHipAttackFall))return;
    if(p->speed.y<-1.3f)p->speed.y=-1.3f;
}
}
