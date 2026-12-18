#pragma once
namespace {
static void reset() {
    extensions::clear();
    // Prior-frame draws can still reference the pickup and suit models.
    if(session || draw)dynamicgfx::finishDraws();
#if TWIN_CREDITS
    roll::clear();
#endif
#if TWIN_PANELS || TWIN_BLAST
    houses::clear();
#endif
#if TWIN_EXCLUSIVES
    exclusive::clear();
#endif
#if TWIN_RESCUE
    rescue::gameplay.clear();
#if TWIN_PATROL_GOOMBA
    patrol_goomba::dispose();
#endif
#if TWIN_FRIENDS
    guest::passenger.clear();
#endif
#endif
#if TWIN_MOUNT
    riding::clear();
#if TWIN_MUSIC
    wii_music::updateRider(false);
#endif
#endif
    // The native game already carries Fire between pipes. Remember only
    // which flavour it was until the next live form can be checked.
    if(session)retained=departing?outfit::Plain:form;
    departing=false;
    if(flightView && PlayerMgr::instance()) {
        auto* p=PlayerMgr::instance()->getPlayer(0);
        if(p && &p->key==controls && p->scrollMode==2)p->scrollMode=0;
    }
    playback.reset();clearance={};inPipe=airborne=false;
    flightView=false;scripted=false;channel={};blink=outfit::Plain;blinkTicks=0;
    if(wardrobe.worn!=outfit::Plain && PlayerMgr::instance()) {
        auto* p=PlayerMgr::instance()->getPlayer(0);
        if(p && &p->key==controls) wardrobe.equip(p,outfit::Plain);
    }
#if TWIN_REMOTE_LIFTS
    wii_remote::clear();
#endif
#if TWIN_LAVA_JETS
    wii_lava::clear();
#endif
#if TWIN_PALMS
    wii_palms::clear();
#endif
#if TWIN_POKEY
    wii_pokey::clear();
#endif
#if TWIN_GEYSERS
    wii_geyser::clear();
#endif
    #if TWIN_PIPES
    wii_pipe::clear();
#endif
#if TWIN_TOWER_BLOCKS
    wii_tower::clear();
#endif
#if TWIN_FLYING_LIFTS
    wii_flying::clear();
#endif
#if TWIN_GUIDE_RAILS
    wii_guide::clear();
#endif
#if TWIN_ROTORS
    wii_rotor::clear();
#endif
#if TWIN_SIGNS
    wii_sign::clear();
#endif
#if TWIN_LARRY_BLOCKS
    castle_larry::clear();
    larry_floor::clear();
    larry_blocks::clear();
#endif
#if TWIN_WAKAME
    wii_wakame::clear();
#endif
#if TWIN_FLORA
    wii_flora::clear();
#endif
#if TWIN_BUSHES
    wii_bush::clear();
#endif
#if TWIN_ROLLING_HILLS
    wii_hills::clear();
#endif
#if TWIN_COIN_MOTION
    wii_coins::clear();
#endif
#if TWIN_BOLT_MUSHROOMS
    wii_bolts::clear();
#if TWIN_CAPS
    wii_caps::clear();
#endif
#endif
#if TWIN_ICICLES
    wii_icicle::clear();
#endif
#if TWIN_FLOES
    wii_floe::clear();
#endif
#if TWIN_ICE_SNAKE
    wii_snake::clear();
#endif
#if TWIN_CRYSTALS
    wii_crystals::clear();
#endif
#if TWIN_BEAMS
    wii_beam::clear();
#endif
#if TWIN_PIPE_HILLS
    wii_burrow::clear();
#endif
#if TWIN_CLAMPY
    wii_clamp::clear();
#endif
#if TWIN_CLOUD_BLOCKS
    wii_cloud::clear();
#endif
    nativeBud.clear();
#if TWIN_THAW
    wii_thaw::clear();
#endif
#if TWIN_WATER_BALLS
    wii_bubbles::reset();
#endif
#if TWIN_MIST
    wii_mist::reset();
#endif
#if TWIN_STORM
    wii_storm::reset();
#endif
    reserveBud.clear();
    for(auto& item:reservePrizes)item.clear();
    pocket.finishRoom();drawingGift=nullptr;
    for(auto& item:tryOn)item.clear();
    session=false;
    frostrender::clear();
    sim.clear(game);
#if TWIN_CUBES
    game.pile={};
#if TWIN_POW_BLOCKS
    wii_pow::clear();
#endif
#endif
    flakes={};
    flower=powered=false;
    form=pending=outfit::Plain;wardrobe={};moves={};nativeVolley=0;
    controls=nullptr;activeRig=nullptr; frame=0; picker=false; wasTouched=false; choice=0;choiceAge=0; shootReady=false;
}
static void quad(float x,float y,float w,float h,const sead::Color4f& color,float depth) {
    draw->setColor(color);
    draw->drawQuad(Vec3f(x,y,game.z+depth),Vec2f(w,h),Vec3i(0,0,0),Vec3f(1,1,1),game.z+depth);
}
} // namespace

// Ground skids also have a native looping emitter. Suppress only the
// active Penguin's own slip cloud while on its belly. Ordinary dashes,
// landings, braking, other actors and special terrain use their own calls.
mw_bl(0x001F79C4)
u32 iceSlipCloud(int player,UnkEffectType* handle,u32 effect,const Vec3f* at,
                 const Vec3i* angle,const Vec3f* scale) {
    if(session && controls && !scripted && form==outfit::Penguin && moves.sliding() &&
       effect>=BR_Mr_SlipSmoke && effect<=BR_Mr_SlipSmoke_3 && PlayerMgr::instance()) {
        auto* p=PlayerMgr::instance()->getPlayer(0);
        if(p && &p->key==controls && &p->slipEffect==handle)return 0;
    }
    using Emit=u32(*)(int,UnkEffectType*,u32,const Vec3f*,const Vec3i*,const Vec3f*);
    return reinterpret_cast<Emit>(0x001D0C00)(player,handle,effect,at,angle,scale);
}

// The map owns a second MarioModel. Bind only the model passed by the
// CourseSelectPlayer matrix update, never the title or character preview.
static MarioModel* mapRig;
static outfit::Moves mapMoves;
static outfit::Playback mapPlay;
static bool mapMoving;
