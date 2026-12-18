#pragma once
static bool changing(PlayerObject* p) {
    // Gold writes targetPowerup first. The active event may keep flashing
    // the old model even after the logical ID has already caught up.
    return p->targetPowerup!=p->powerup || p->isChangeActive;
}
static bool unsafeToChange(PlayerObject* p) {
    return p->isStatus(PlayerStatus::cPendingDelete) || p->isStatus(PlayerStatus::cStunned) ||
           p->isStatus(PlayerStatus::cStone) || p->isStatus(PlayerStatus::cDisableStateChange);
}
static void selectPower(PlayerObject* p) {
    // Native ButtonRect reads the same touch sample, in 320x240 pixels.
    auto* input=reinterpret_cast<volatile u8*>(0x006A355C);
    const bool down=input[0]!=0;
    const bool press=down && !wasTouched;
    wasTouched=down;
    if(unsafeToChange(p) && !changing(p)) {
        picker=false;choice=0;return;
    }
    if(press) {
        int x=*reinterpret_cast<volatile s16*>(input+10);
        int y=*reinterpret_cast<volatile s16*>(input+12);
        if(picker) {
            picker=false;choice=0;choiceAge=0;
            choice=picker_ui::pick(x,y,TWIN_PENGUIN,TWIN_PROPELLER);
        } else if(picker_ui::button(x,y))picker=true;
    }
    if(!choice)return;
    // A single replaceable tap, not a backlog. Never start a second
    // change event or replace a live lift/throw on the same actor.
    if(++choiceAge>150) {choice=0;return;}
    if(changing(p) || pending!=outfit::Plain || pocket.receiving || pocket.writing ||
       sim.motion.locked() || sim.motion.throwing() || !activeRig || activeRig!=p->modelMgr.model)return;
    if(activeRig->curPowerupId==Powerup::cMega && p->powerup!=Powerup::cMega)return;
    int pick=choice;
    choice=0;
    if(pick==9) {
        // Native invincibility, music, model and countdown.
        reinterpret_cast<void(*)(PlayerObject*,int,int)>(0x0027BF4C)(p,0,600);
        return;
    }
    const unsigned char table[8]={TWIN_ICE?2:0,2,6,1,3,5,4,7};
    if(pick<1 || pick>11)return;
    Powerup target=pick>9?Powerup::cFire:static_cast<Powerup>(table[pick-1]);
    Form next=pick==1&&TWIN_ICE?outfit::Ice:pick==10?outfit::Penguin:pick==11?outfit::Propeller:outfit::Plain;
    if(next!=outfit::Plain && next==form && target==p->powerup)return;
    if(target==Powerup::cMega && (!p->modelMgr.model || !p->modelMgr.model->models[4])) return;
    if(next==outfit::Plain && target==p->powerup && !(form!=outfit::Plain && target==Powerup::cFire))
        target=Powerup::cSmall;
    const Powerup prior=p->powerup;
    const auto request=reinterpret_cast<bool(*)(PlayerObject*,Powerup)>(0x00267B68);
    // The Mega shrink event only installs the Small, Mini or Super rig.
    // A direct Mega -> Fire request, for example, leaves a Super body
    // with Fire logic indefinitely. Let the native shrink finish before
    // requesting a different body. The same one-slot queue still handles
    // interruption, replacement, expiry and course cleanup.
    if(prior==Powerup::cMega && target!=Powerup::cSmall &&
       target!=Powerup::cMini && target!=Powerup::cSuper) {
        if(request(p,Powerup::cSuper)) {
            choice=pick;
            choiceAge=0;
        }
        return;
    }
    const bool same=prior==target;
    if(same || request(p,target)) {
        if(target!=Powerup::cSmall && (!same || form!=next))stash(prior,form);
        if(same && target==Powerup::cFire && form!=next && !outfit::suit(next))
            playSfx(next==outfit::Ice?u32(IceGrow):u32(SE_PLY_CHANGE_BIG),p->position,false);
        form=p->powerup==Powerup::cFire?next:outfit::Plain;
        pending=next!=form?next:outfit::Plain;
        powered=outfit::cold(form);
        shootReady=false;
        flower=false;
        game.burst(marker);
    }
}

// The game keeps its normal form IDs. Its item collector calls this same
// function to queue a transformation and update the target powerup.
