#pragma once
mw_pre(0x0042B368)
void iceDraw() {
#if TWIN_TILT_PLATFORMS
    wii_tilt::draw(session,game.z,activeRig && activeRig->isLuigi);
#endif
#if TWIN_POW_BLOCKS
    wii_pow::draw(game,session && !scripted);
#endif

#if TWIN_CLOUD_BLOCKS
    wii_cloud::draw(session, game.z);
#endif
#if TWIN_CLAMPY
    wii_clamp::draw(session, game.z);
#endif
#if TWIN_CRYSTALS
    wii_crystals::draw();
#endif
#if TWIN_BEAMS
    wii_beam::draw();
#endif
#if TWIN_PIPE_HILLS
    wii_burrow::draw();
#endif
#if TWIN_FLOES
    wii_floe::draw(session && !scripted,game.z);
#endif
#if TWIN_ICE_SNAKE
    wii_snake::draw(session && !scripted,game.z);
#endif
#if TWIN_ICICLES
    wii_icicle::draw(session && !scripted,game.z);
#endif
#if TWIN_BOLT_MUSHROOMS
    wii_bolts::draw(session,game.z);
#if TWIN_CAPS
    wii_caps::draw(session,game.z);
#endif
#endif
#if TWIN_ROLLING_HILLS
    wii_hills::draw();
#endif
#if TWIN_LARRY_BLOCKS
    larry_floor::draw();
    castle_larry::draw();
#endif
#if TWIN_WAKAME
    wii_wakame::draw(frame);
#endif
#if TWIN_FLORA
    wii_flora::draw(frame);
#endif
#if TWIN_BUSHES
    wii_bush::draw(frame);
#endif
#if TWIN_SIGNS
    wii_sign::draw();
#endif
#if TWIN_GUIDE_RAILS
    wii_guide::draw(session,game.z);
#endif
#if TWIN_CREDITS
    roll::draw();
#endif
#if TWIN_PANELS || TWIN_BLAST
    houses::draw();
#endif
#if TWIN_WATER_BALLS
    wii_bubbles::scene.draw(session && !scripted,game.z);
#endif
#if TWIN_MIST
    wii_mist::scene.draw(session,game.z);
#endif
#if TWIN_STORM
    wii_storm::scene.draw(session && !scripted,game.z);
#endif
#if TWIN_LAVA_JETS
    wii_lava::draw(session && !scripted,game.z);
#endif
    if(session && !scripted && pocket.flying())prepareGifts();
    if(!session || scripted || (!flower && !sim.busy() && !flakes.active() &&
        !tryOn[0].active && !tryOn[1].active && moves.mode==outfit::Free)) {
        if(draw)draw->swapBuffers();
        return;
    }
    for(int j=0;j<2;++j)if(tryOn[j].active && !tryOn[j].make(j))tryOn[j].active=false;
    if(!draw) {
        auto* heap=effectBuffers.open(192,sizeof(art::atlas)+sizeof(art::wind));
        if(!heap)return;
        draw=new(renderSpace) SimpleRenderer();
        if(!painter.init(draw,heap)) draw->initialize(heap,96);
        draw->setRenderLayer(SimpleRenderer::RenderLayer::cTranslucent);
    }
    draw->swapBuffers();
    painter.depth=game.z;
    if(painter.data) {
        if(flower && absval(bud.x-marker.x)<224) {
            auto* mgr=sead::HeapMgr::instance();
            if(Renderer::instance() && mgr && nativeBud.make(mgr->getCurrentHeap())) {
                const float k=art::Painter::wave(frame*2);
                painter.put(art::spark,bud.x+8,bud.y+11+2*k,3+1.5f*k,5+1.5f*k,12);
                painter.put(art::spark,bud.x-8,bud.y+6-2*k,3-1.5f*k,5-1.5f*k,12);
            } else painter.bud(bud,frame);
        }
        if(moves.mode!=outfit::Free && activeRig)painter.suit(moves,marker,frame);
        // The projectile and its impact own their particles. Wearing Ice or
        // Penguin alone should never generate a permanent sparkle.
        for(int i=0;i<ice::maxBlocks;i++) if(sim.blocks[i].active() && sim.blocks[i].phase!=Phase::Sinking) {
            if(sim.blocks[i].phase==Phase::Held)painter.depth=game.z+18.f;
#if TWIN_POW_BLOCKS
            if(!wii_pow::lifted(sim.blocks[i]))
#endif
            painter.encase(sim.blocks[i],frame,i);
            painter.depth=game.z;
        }
        for(int i=0;i<ice::maxShots;++i) {
            const auto& shot=sim.shots[i];
            if(!shot.life)continue;
            if(!frostrender::live[i].visible())painter.ball(shot,frame);
            else painter.waterTrail(shot,frame);
        }
        for(const auto& f:flakes.ring) painter.spray(f);
    } else {
        // Visible fallback on a heap without GPU access.
        if(flower && absval(bud.x-marker.x)<224) {
            quad(bud.x,bud.y+4,4,8,{.1f,.8f,.2f,1},1);
            quad(bud.x,bud.y+10,16,11,{.1f,.6f,1,1},3);
            quad(bud.x,bud.y+10,9,6,{1,1,1,1},5);
        }
        for(const auto& b:sim.blocks) if(b.active() && b.phase!=Phase::Sinking) {
            const auto& r=b.body;
            quad(r.x,r.y+r.h*.5f,r.r*2,r.h,{.25f,.8f,1,.54f},14);
            quad(r.x,r.top(),r.r*2,1.75f,{.8f,1,1,1},15);
        }
        for(const auto& s:sim.shots)if(s.life) {
            quad(s.drawX(),s.drawY(),9,9,{.2f,.7f,1,1},5);
            quad(s.drawX(),s.drawY(),6,6,{1,1,1,1},6);
        }
    }
    draw->draw();
}

// Detach a platform before its owning actor is destroyed, even off-camera.
// Skip the initial PC-relative literal load. The next instruction saves LR.
