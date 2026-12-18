#pragma once
mw_bl(0x001FF354)
void iceControls(PlayerKey* keys) {
    keys->execute();
    if(!session || controls!=keys || isPaused || scripted)return;
    PlayerObject* p=reinterpret_cast<PlayerObject*>(reinterpret_cast<u8*>(keys)-0x10e0);
    if(p->isInDemo || p->isStatus(PlayerStatus::cInsideDokan) || p->isStatus(PlayerStatus::cGoalPoleTouched))return;
    channel.tick();
#if TWIN_FRIENDS
#if TWIN_BOLT_MUSHROOMS
    // On a screw, a second shake drives the linked mushrooms. The first
    // shake belongs to the pickup. Run release must still start the throw.
    if(wii_bolts::scene.active && guest::visit.carried && partner::pose.active) {
        if(partner::pose.lifting() || partner::pose.throwing() ||
           !(keys->buttonsHeld&PlayerKey::BUTTON_RUN))wii_bolts::release(moves);
        else if(wii_bolts::controlsFor(keys,p,contact(p),moves))return;
    }
#endif
    if(guest::passenger.direct(keys,p))return;
#endif
#if TWIN_COMPANIONS
    if(roll::lift(keys,p))return;
#endif
#if TWIN_BLAST
    if(houses::direct(keys,p))return;
#endif
#if TWIN_RESCUE
    if(rescue::gameplay.watching()){
        rescue::gameplay.direct(keys,p);
        return;
    }
#endif
#if TWIN_MOUNT
    if(riding::controlsFor(keys))return;
#endif
    auto c=contact(p);
#if TWIN_BOLT_MUSHROOMS
    if(wii_bolts::controlsFor(keys,p,c,moves))return;
#endif
    if(form==outfit::Penguin && c.ice && !c.blocked && !moves.sliding()) {
        p->offNowBgCross(BgCross::cIce);p->onNowBgCross(BgCross::cIceNoSlip);
    }
    if(TWIN_SPIN || form==outfit::Propeller)
        moves.controls(c,keys->buttonsHeld,keys->buttonsPressed);
    else {
        unsigned shake=keys->buttonsHeld&PlayerKey::BUTTON_ACTION;
        unsigned edge=keys->buttonsPressed&PlayerKey::BUTTON_ACTION;
        keys->buttonsHeld&=~PlayerKey::BUTTON_ACTION;
        keys->buttonsPressed&=~PlayerKey::BUTTON_ACTION;
        moves.controls(c,keys->buttonsHeld,keys->buttonsPressed);
        keys->buttonsHeld|=shake;keys->buttonsPressed|=edge;
    }
    if(moves.event==outfit::Dive && !c.floor) {
        // Gold normally requires neutral, Down, then four held samples.
        // Feed the final sample through its normal ground-pound gate so
        // brick, question block and enemy contacts run in the game.
        keys->_91=keys->hipAttackHoldStart=1;
        keys->hipAttackHoldCount=3;
        keys->buttonsHeld&=~PlayerKey::BUTTON_UP;
    }
    if(!sim.motion.active)return;
    u32 mask=PlayerKey::BUTTON_ACTION|PlayerKey::BUTTON_DOWN;
    if(sim.motion.locked())mask|=PlayerKey::BUTTON_LEFT|PlayerKey::BUTTON_RIGHT|PlayerKey::BUTTON_JUMP;
    keys->buttonsHeld&=~mask;
    keys->buttonsPressed&=~mask;
}

// Growth and damage alternate the rendered form independently of the
// logical power-up. Change the shared vertex streams with each flash.
