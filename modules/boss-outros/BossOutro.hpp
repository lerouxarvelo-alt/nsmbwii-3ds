#pragma once
// USA Gold BossDemo::executeState_BattleEdDemo. Keep WaitPlayers through
// RemoveUI (0..4). Gold branches directly to ExitLevel (14) at 0x40648c
// if there is no post-fight actor. Only skip OpenExit (7) or CreateEdActor
// (11) for the borrowed fights, after the key, fanfare and time bonus.
namespace outro {
static bool borrowed(unsigned key){
    unsigned w=key>>8,s=key&255;
    return w>=1&&w<=7&&(s==22||s==24);
}
static bool shouldExit(unsigned key,unsigned step){
    return (step==7||step==11)&&borrowed(key);
}
#ifndef HOST_OUTRO
mw_pre(0x004060ac)
void finish(void* boss) {
    if(!boss||!campaign::wii||!campaign::returning)return;
    auto& step=*(static_cast<u8*>(boss)+0xffe);
    auto key=campaign::levelKey();
    if(!shouldExit(key,step))return;
    campaign::trace("boss clear",key,step);
    step=14;
}
#endif
}
