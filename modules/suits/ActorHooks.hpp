#pragma once
mw_pre(0x001C6628)
void iceBeforeDelete(fBase* a) {
    if(!session || !a) return;
    const int id=a->getId().getValue();
    pocket.forget(id);
    if(id==owner) { reset(); return; }
    for(int i=0;i<ice::maxBlocks;++i) {
        auto& b=sim.blocks[i];
        if(b.active() && b.enemy.id==id) {
            if(b.phase==Phase::Held)sim.motion={};
            shells[i].detach(); b={};
        }
    }
}
// onDelete returns Wait while the fade is still counting down. Enter
// once, after the conditional return and before the first native release.
mw_pre(0x0042BC7C)
void iceCourseExit() {
#if TWIN_SEA_BUBBLES
    wii_sea_fx::clear();
#endif
#if TWIN_WATER_BALLS
    wii_bubbles::scene.clear();
    wii_bubbles::unload(ResourceMgr::instance);
#endif
#if TWIN_MIST
    wii_mist::scene.clear();
#endif
#if TWIN_STORM
    wii_storm::scene.clear();
#endif
    reset();

#if TWIN_TILT_PLATFORMS
    wii_tilt::unload(ResourceMgr::instance);
#endif
#if TWIN_POW_BLOCKS
    wii_pow::unload(ResourceMgr::instance);
#endif
#if TWIN_LAVA_JETS
    wii_lava::unload(ResourceMgr::instance);
#endif
#if TWIN_PALMS
    wii_palms::unload(ResourceMgr::instance);
#endif
#if TWIN_POKEY
    wii_pokey::unload(ResourceMgr::instance);
#endif
#if TWIN_GEYSERS
    wii_geyser::unload(ResourceMgr::instance);
#endif
    #if TWIN_PIPES
    wii_pipe::unload(ResourceMgr::instance);
#endif
#if TWIN_TOWER_BLOCKS
    wii_tower::unload(ResourceMgr::instance);
#endif
#if TWIN_FLYING_LIFTS
    wii_flying::unload(ResourceMgr::instance);
#endif
#if TWIN_GUIDE_RAILS
    wii_guide::unload(ResourceMgr::instance);
#endif
#if TWIN_ROTORS
    wii_rotor::unload(ResourceMgr::instance);
#endif
#if TWIN_SIGNS
    wii_sign::unload(ResourceMgr::instance);
#endif
#if TWIN_LARRY_BLOCKS
    castle_larry::unload(ResourceMgr::instance);
    larry_blocks::unload(ResourceMgr::instance);
#endif
#if TWIN_WAKAME
    wii_wakame::unload(ResourceMgr::instance);
#endif
#if TWIN_WATER_ART
    wii_water::unload(ResourceMgr::instance);
#endif
#if TWIN_BUSHES
    wii_bush::unload(ResourceMgr::instance);
#endif
#if TWIN_ROLLING_HILLS
    wii_hills::unload(ResourceMgr::instance);
#endif
#if TWIN_BOLT_MUSHROOMS
    wii_bolts::unload(ResourceMgr::instance);
#if TWIN_CAPS
    wii_caps::unload(ResourceMgr::instance);
#endif
#endif
#if TWIN_ICICLES
    wii_icicle::unload(ResourceMgr::instance);
#endif
#if TWIN_FLOES
    wii_floe::unload(ResourceMgr::instance);
#endif
#if TWIN_ICE_SNAKE
    wii_snake::unload(ResourceMgr::instance);
#endif
#if TWIN_CRYSTALS
    wii_crystals::unload(ResourceMgr::instance);
#endif
#if TWIN_BEAMS
    wii_beam::unload(ResourceMgr::instance);
#endif
#if TWIN_PIPE_HILLS
    wii_burrow::unload(ResourceMgr::instance);
#endif
#if TWIN_CLAMPY
    wii_clamp::unload(ResourceMgr::instance);
#endif
#if TWIN_CLOUD_BLOCKS
    wii_cloud::unload(ResourceMgr::instance);
#endif
    if(draw) {
        dynamicgfx::finishDraws();
        draw->~SimpleRenderer();
        painter.clear();
        draw=nullptr;
        effectBuffers.release();
    }
    for(int i=0;i<2;++i)prize::Item::unload(ResourceMgr::instance,i);
#if TWIN_ROULETTE
    wii_roulette::unload(ResourceMgr::instance);
#endif
#if TWIN_BLAST
    houses::BlastRoom::unload(ResourceMgr::instance);
#endif
#if TWIN_EXCLUSIVES
    exclusive::unload(ResourceMgr::instance);
#endif
#if TWIN_RESCUE
    rescue::Game::unload(ResourceMgr::instance);
#if TWIN_PATROL_GOOMBA
    patrol_goomba::unload(ResourceMgr::instance);
#endif
#endif
#if TWIN_MOUNT
    riding::Model::unload(ResourceMgr::instance);
    riding::Orchard::unload(ResourceMgr::instance);
#endif
}


// Leave the previous list alone during gameplay and drawing. Finish its
// reads only when a blade actually needs to change, immediately before
// Gold flushes FCRAM and queues the finished frame. Both rotors can
// share one wait. Never retain a raw vertex pointer over a room switch.
mw_bl(0x0013A4B8)
u32 iceCommitGraphics(void* start,u32 bytes) {
#if TWIN_EXCLUSIVES
    exclusive::commit();
#endif
#if TWIN_RESCUE
    rescue::gameplay.commit();
#if TWIN_PATROL_GOOMBA
    patrol_goomba::commit();
#endif
#endif
#if TWIN_MOUNT
    if(wardrobe.spinQueued || prize::spinning || riding::model.pending) {
#else
    if(wardrobe.spinQueued || prize::spinning) {
#endif
        dynamicgfx::finishDraws();
        wardrobe.commitRotor();
#if TWIN_MOUNT
        riding::model.commit();
#endif
        if(prize::spinning) {
            prize::spinning->commitRotor(prize::phase);
            prize::spinning=nullptr;
        }
#if TWIN_LAVA_JETS
    }
    if(wii_lava::pending) {
        dynamicgfx::finishDraws();
        wii_lava::commit();
#endif
#if TWIN_GEYSERS
    }
    if(wii_geyser::pending) {
        dynamicgfx::finishDraws();
        wii_geyser::commit();
#endif
    }
#if TWIN_FLYING_LIFTS
    if(wii_flying::pending) {
        dynamicgfx::finishDraws();
        wii_flying::commit();
    }
#endif
#if TWIN_LARRY_BLOCKS
    if(larry_blocks::pending || castle_larry::pending) {
        dynamicgfx::finishDraws();
        larry_blocks::commit();
        castle_larry::commit();
    }
#endif
#if TWIN_WAKAME
    if(wii_wakame::pending) {
        dynamicgfx::finishDraws();
        wii_wakame::commit();
    }
#endif
#if TWIN_POKEY
    wii_pokey::nextList();
#endif
    return reinterpret_cast<u32(*)(void*,u32)>(0x00542654)(start,bytes);
}

// Scope model translation to actor draw calls. Forward the original once.
mw_bl(0x001C55E8)
fBase::Result iceActorDraw(fBase* a) {
    const int previous=frostpose::drawing;
#if TWIN_FRIENDS
    if(session && a && a->getId().getValue()==owner)guest::passenger.draw();
#endif
#if TWIN_BLAST
    if(session && a && a->getId().getValue()==owner)houses::models();
#endif
#if TWIN_EXCLUSIVES
    if(session && !scripted && a && a->getId().getValue()==owner && Renderer::instance())
        exclusive::draw(game.z);
#endif
#if TWIN_RESCUE
    if(session && !scripted && a && a->getId().getValue()==owner && Renderer::instance())
        rescue::gameplay.draw(marker.x,game.z);
#endif
#if TWIN_MOUNT
    const bool wasCargo=riding::drawCargo;
    riding::drawCargo=session && riding::cargo(a);
    if(session && (!scripted || riding::presenting()) && a && a->getId().getValue()==owner && Renderer::instance()
       && (riding::presenting() || ice::absval(riding::mount.x-marker.x)<300))
        riding::model.draw(riding::mount,game.z,riding::goal,activeRig);
    if(session && !scripted && a && a->getId().getValue()==owner && Renderer::instance())
        riding::orchard.draw(campaign::levelKey(),riding::mount,marker.x,game.z);
#if TWIN_POKEY
    if(session && !scripted && a && a->getId().getValue()==owner && riding::mount.visible && riding::mount.cargo)
        wii_pokey::carry(riding::mount.captured,riding::mount.offsetX,riding::mount.offsetY,game.z);
#endif
#endif
    if(session && flower && a && a->getId().getValue()==owner && nativeBud.model && Renderer::instance() && absval(bud.x-marker.x)<224) nativeBud.present(bud,game.z);
    if(session && a && a->getId().getValue()==owner && Renderer::instance())
        for(int j=0;j<2;++j)if(tryOn[j].active && absval(tryOn[j].box.x-marker.x)<224)
            tryOn[j].present(j,frame,game.z);
    frostpose::drawing=session ? frostpose::find(sim,a) : -1;
    auto* outer=drawingGift;
    drawingGift=session && a && pocket.flying() && pocket.find(a->getId().getValue())!=outfit::Plain?
                static_cast<ItemBase*>(a):nullptr;
#if TWIN_POKEY
    auto* priorPokey=wii_pokey::scope(a);
#endif
    auto result=reinterpret_cast<fBase::Result(*)(fBase*)>(0x001C701C)(a);
#if TWIN_POKEY
    wii_pokey::drawing=priorPokey;
#endif
    drawingGift=outer;
    frostpose::drawing=previous;
#if TWIN_MOUNT
    riding::drawCargo=wasCargo;
#endif
    return result;
}

mw_pre(0x00429A1C)
void iceMoveModel(Renderer*,SkeletalModelWrapper* wrapper) {
    if(session) frostpose::relocate(sim,wrapper,game.z);
#if TWIN_MOUNT
    if(session)riding::relocate(wrapper);
#endif
}
