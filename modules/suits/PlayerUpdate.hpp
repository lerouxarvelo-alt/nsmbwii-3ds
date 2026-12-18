#pragma once
static bool requestFlower(PlayerObject* p) {
    using Request = bool (*)(PlayerObject*, Powerup);
    return reinterpret_cast<Request>(0x00267B68)(p,Powerup::cFire);
}
mw_pre(0x002637A8)
void iceFrame(PlayerObject* p) {
    if(!p)return;
    if(isPaused) {choice=0;return;}
    if(!PlayerMgr::instance() || PlayerMgr::instance()->numPlayers()!=1 ||
       !ready(p) ||
       !CourseActorMgr::instance() || !TileMgr::instance) {
        if(session) reset();
        return;
    }
    if(session && (owner!=p->getId().getValue() || controls!=&p->key || game.layer!=p->layer)) reset();
    // Lava sets OutOfPlay at the splash, while Gold still draws the same
    // Fire rig for both the recoil and the fall. Keep only its costume
    // active until actor teardown. Never transfer it to the next life.
    if(p->isStatus(PlayerStatus::cOutOfPlay)) {
        if(!session)return;
        if(form==outfit::Plain || !activeRig || activeRig!=p->modelMgr.model) {
            reset();
            return;
        }
        if(!departing) {
            departing=scripted=true;
            picker=shootReady=powered=false;
            choice=0;
            pending=outfit::Plain;
            if(flightView && p->scrollMode==2)p->scrollMode=0;
            flightView=false;
            playback.blend.clear();
            frostrender::clear();
        }
        return;
    }
    // A retry can reuse the actor without going through a map load.
    if(departing)reset();
    ++playback.tick;
#if TWIN_LARRY_BLOCKS
    larry_floor::tick(playback.tick);
    castle_larry::tick(p);
#endif
#if TWIN_TOWERS
    tower::tick(p);
#if TWIN_LARRY_SHOTS
    larry_shots::tick();
#endif
#endif
#if TWIN_CRYSTALS
    wii_crystals::tick(p);
#endif
#if TWIN_BEAMS
    wii_beam::tick(p);
#endif
#if TWIN_PIPE_HILLS
#if TWIN_MOUNT
    wii_burrow::tick(p,riding::mount.mounted());
#else
    wii_burrow::tick(p);
#endif
#endif
    bool wasScripted=scripted;
    inPipe=p->isStatus(PlayerStatus::cInsideDokan);
    scripted=p->isInDemo || inPipe || p->isStatus(PlayerStatus::cStopExecute) ||
             p->isStatus(PlayerStatus::cGoalPoleTouched) || p->isStatus(PlayerStatus::cDemoControl);
    activeRig=p->modelMgr.model;
    airborne=!p->isNowBgCross(BgCross::cFoot);
    clearance.step(session && form==outfit::Propeller,inPipe,scripted,airborne,p->position.y,activeRig && activeRig->isLuigi);
    if(scripted) {
        if(!session)return;
#if TWIN_FRIENDS
        guest::passenger.demo(p);
#endif
#if TWIN_MOUNT
        riding::transition(p);
#if TWIN_MUSIC
    wii_music::updateRider(riding::mount.mounted());
#endif
#endif
        if(!wasScripted) {
            if(flightView && p->scrollMode==2)p->scrollMode=0;
            flightView=false;
            unsigned angle=moves.rotor;
            moves.reset(form);
            moves.rotor=angle;
            picker=false;choice=0;shootReady=false;channel={};
            frostrender::clear();
            // Leave the carried block in the departing room. Never keep
            // a stale hand target through a pipe or a course-clear demo.
            if(inPipe || p->isInDemo || p->isStatus(PlayerStatus::cGoalPoleTouched)) {
                for(int j=0;j<ice::maxBlocks;j++)
                    if(sim.blocks[j].phase==Phase::Held)sim.finish(game,j,End::Lost);
                sim.motion={};
                for(auto& shot:sim.shots)shot.life=0;
                flakes={};
            }
        }
        // The player is still drawn in pipes and at the pole. Preserve
        // suit proportions without applying a stale landing or swim pose.
        if(activeRig && form==outfit::Propeller) {
            moves.rotor=(moves.rotor+650)&65535;
            wardrobe.rotor(moves.rotor);
        }
        return;
    }
    flakes.tick();
    pocket.tick();
#if TWIN_SECRETS
#if TWIN_MOUNT
    wii_secret::miniPassage(p,!session,riding::mount.mounted());
#else
    wii_secret::miniPassage(p,!session,false);
#endif
#endif
    Form beforeEquip=form;
    if(!session) {
        owner=p->getId().getValue();
        session=true;
        if(stockEnabled())pocket.sync(ScCourse::instance()->getPlayerStateData()->inventoryItems[0]);
        form=p->powerup==Powerup::cFire?retained:outfit::Plain;
        retained=outfit::Plain;beforeEquip=form;
        powered=outfit::cold(form);
        // Only an explicit demonstration build can create loose pickups.
        // Check the real entrance for Gold as well as the routed Wii stage.
        // Any Item solely controls the touch menu, including after a retry.
        const bool starting=TWIN_STARTING_ITEMS && form==outfit::Plain &&
            prize::start() && (!campaign::wii || campaign::levelKey()==0x101);
        flower=starting&&TWIN_ICE;
        budFall=0;
        bud={p->position.x+(p->direction==Direction::cLeft?-42:42),p->position.y+1,7,16};
        if(starting && p->position.x>90 && p->position.x<125) {
            for(int j=0;j<2;++j) {
                tryOn[j].box={p->position.x-(j?70.f:36.f),p->position.y,8,18};
                tryOn[j].active=j?TWIN_PROPELLER:TWIN_PENGUIN;
            }
        }
        controls=&p->key;
        lastForm=p->powerup;
    }
    game.layer=p->layer;game.z=p->position.z;
#if TWIN_CREDITS
    roll::tick(p);
#endif
#if TWIN_PANELS || TWIN_BLAST
    houses::tick(p);
#endif
    if(pending!=outfit::Plain) {
        if(p->powerup==Powerup::cFire) {form=pending;pending=outfit::Plain;}
        else if(p->targetPowerup!=Powerup::cFire)pending=outfit::Plain;
    }
    if(p->powerup!=Powerup::cFire)form=outfit::Plain;
    powered=outfit::cold(form);
    extensions::tick(p);
#if TWIN_MAP
    campaign::startPower(p);
#endif
    if(TWIN_PICKER && campaign::anyItem()
#if TWIN_RESCUE
       && !rescue::gameplay.watching()
#endif
    )selectPower(p);
    else {picker=false;choice=choiceAge=0;wasTouched=false;}
    bool shot=powered && p->powerup==Powerup::cFire && shootReady;
    shootReady=false;
    const auto& hit=p->aCollisionCheck.info;
    Player in={{p->position.x,p->position.y,hit.halfSize.x>0 ? hit.halfSize.x : 6.f,
                hit.halfSize.y>0 ? hit.halfSize.y*2 : 26.f},
               p->direction==Direction::cLeft ? -1 : 1,shot,
               (p->key.buttonsHeld&PlayerKey::BUTTON_RUN)!=0,
               p->isStatus(PlayerStatus::cHipAttackFall) || p->isStatus(PlayerStatus::cHipAttackLand),
               p->powerup!=Powerup::cMini && p->powerup!=Powerup::cMega && !p->isCarry(),
               p->speedX,p->speed.y,p->starTimer!=0 || p->powerup==Powerup::cMega};
    bool waterState=p->isStatus(PlayerStatus::cSwim);
    in.swimming=waterState && !p->isNowBgCross(BgCross::cFoot);
    in.swim=p->isNowBgCross(BgCross::cWaterShallow) || waterState;
    in.air=in.swimming || (!p->isNowBgCross(BgCross::cFoot) && absval(in.vy)>.05f);
    if(p->powerup!=lastForm && (p->powerup==Powerup::cSmall || p->powerup==Powerup::cSuper)) {
        // Let a hit play the normal recoil. Drop the block and stop the
        // action on the frame the native player loses their current form.
        in.canGrab=false;
        if(sim.motion.active)sim.motion={};
    }
    lastForm=p->powerup;
    in.shortForm=p->powerup==Powerup::cSmall;
    if(activeRig) {
        auto id=activeRig->currAnimId;
        in.idle=id==AnimId::cWait_L?-1:id==AnimId::cWait_R?1:0;
    }
    marker=in.body;
#if TWIN_FRIENDS
    guest::passenger.tick(p);
#endif
#if TWIN_EXCLUSIVES
    exclusive::tick(p,marker,game.z);
#endif
#if TWIN_RESCUE
    rescue::gameplay.tick(p,marker,game.z);
#endif
    if(flower) {
        // A pipe exit or falling start should never leave a pickup overhead.
        float surface=0;
        const bool wet=game.water(bud,surface) && bud.y<surface;
        budFall=minf(budFall+(wet?.035f:.16f),wet?.85f:2.75f);
        for(float left=budFall;left>0;left-=1) {
            float dy=minf(left,1);
            if(Sim::floorAt(game,bud,-dy)) {budFall=0;break;}
            bud.y-=dy;
        }
        if(game.hostileLiquid(bud) || bud.y<marker.y-310) flower=false;
    }
    if(flower && bud.touches(in.body) && p->powerup!=Powerup::cMega && !changing(p) && !unsafeToChange(p)) {
        const Powerup prior=p->powerup;
        const bool alreadyFire=prior==Powerup::cFire;
        if(alreadyFire || requestFlower(p)) {
            stash(prior,form);
            if(alreadyFire)playSfx(IceGrow,p->position,false);
            powered=alreadyFire;
            form=alreadyFire?outfit::Ice:outfit::Plain;
            pending=alreadyFire?outfit::Plain:outfit::Ice;
            flower=false;
            game.burst(bud);
        }
    }
    for(int j=0;j<2;++j) {
        auto& item=tryOn[j];
        if(!item.active || !item.model || !item.box.touches(in.body) || p->powerup==Powerup::cMega ||
           changing(p) || unsafeToChange(p))continue;
        const Powerup prior=p->powerup;
        const bool ready=prior==Powerup::cFire;
        if(ready || requestFlower(p)) {
            stash(prior,form);
            Form next=j?outfit::Propeller:outfit::Penguin;
            form=ready?next:outfit::Plain;pending=ready?outfit::Plain:next;
            powered=outfit::cold(form);flower=false;
            game.burst(item.box);
            item.active=false;
        }
    }
    if(blinkTicks)--blinkTicks;
    if(beforeEquip!=outfit::Plain && form==outfit::Plain && p->powerup!=Powerup::cFire) {
        blinkTicks=45;
        blink=beforeEquip;
    } else if(p->powerup==Powerup::cFire)blinkTicks=0;
    displayForm(p);
    if(moves.form!=form) moves.reset(form);
    auto now=contact(p);
#if TWIN_TILT_PLATFORMS
    wii_tilt::tick(p,activeRig && activeRig->isLuigi);
#endif
#if TWIN_CLOUD_BLOCKS
    wii_cloud::tick(p);
#endif
#if TWIN_CLAMPY
    if(wii_clamp::tick(p, now.blocked))now.blocked=true;
#endif
#if TWIN_COIN_MOTION
#if TWIN_BOLT_MUSHROOMS
    wii_bolts::tick(p);
#if TWIN_CAPS
    wii_caps::tick(p);
#endif
#endif
    wii_coins::tick(p);
#endif
#if TWIN_ROLLING_HILLS
    wii_hills::tick(p);
#endif
#if TWIN_THAW
    wii_thaw::tick(p);
#endif
#if TWIN_FLYING_LIFTS
    wii_flying::tick(p);
#endif
#if TWIN_GEYSERS
    wii_geyser::apply(p,now);
#endif
#if TWIN_ICICLES
    wii_icicle::tick(p,in,now);
#endif
#if TWIN_FLOES
    wii_floe::tick(p);
#endif
#if TWIN_ICE_SNAKE
    wii_snake::tick(p,in,now);
#endif
#if TWIN_LAVA_JETS
    wii_lava::tick(p,now);
#endif
#if TWIN_TERRAIN
    wii_terrain::apply(p,now);
#if TWIN_WATER_BALLS
    wii_bubbles::tick();
#endif
#if TWIN_STORM
    wii_storm::tick(p,now);
#endif
#endif
#if TWIN_MIST
    wii_mist::tick(p,moves.flying(),!now.floor);
#endif
#if TWIN_POKEY
    wii_pokey::tick();
#endif
#if TWIN_MOUNT
    riding::tick(p,in,now);
#if TWIN_MUSIC
    wii_music::updateRider(riding::mount.mounted());
#endif
    if(riding::mount.mounted())moves.reset(form);
    else moves.update(now);
#else
    moves.update(now);
#endif
#if TWIN_BOLT_MUSHROOMS
    wii_bolts::pose(p,moves);
#endif
    wardrobe.rotor(moves.rotor);
    if(moves.event==outfit::Launch && moves.fromGround)
        spawnEffect(BR_Mr_LandSmoke_1,p->position);
    if(moves.event==outfit::DrillHit)
        spawnEffect(BR_Mr_LandSmokeStar_1,p->position);
    suitAudio(p,beforeEquip);
    moves.event=outfit::Quiet;
    if(moves.setX)p->speedX=p->speed.x=moves.x;
    if(moves.setY) {
        float compensation=(moves.flying() || moves.skipping || moves.mode==outfit::Paddle)?
            clamp(-p->accelerationY,0,.34f):0;
        p->speed.y=moves.y+compensation;
    }
#if TWIN_MOUNT
    const bool needsLiftView=moves.flying() || riding::mount.mounted();
    if(needsLiftView && p->scrollMode==0) {p->scrollMode=2;flightView=true;}
    if(!needsLiftView && flightView) {
#else
    if(moves.flying() && p->scrollMode==0) {p->scrollMode=2;flightView=true;}
    if(!moves.flying() && flightView) {
#endif
        if(p->scrollMode==2)p->scrollMode=0;
        flightView=false;
    }
#if TWIN_WATER_BALLS
    float slideY;
    if(moves.onWater && wii_bubbles::slideLevel(p->position,slideY)) {
        p->speed.y=clamp((slideY-1.f-p->position.y)*.55f,-1.5f,1.6f)+clamp(-p->accelerationY,0,.34f);
#else
    if(moves.onWater && TileMgr::instance) {
        p->speed.y=clamp((TileMgr::instance->liquidLevel-1.f-p->position.y)*.55f,-1.5f,1.6f)+clamp(-p->accelerationY,0,.34f);
#endif
    }
    if(moves.sliding()) {
        in.shoot=false;in.canGrab=false;
        Target foe;
        Box edge={in.body.x+moves.dir*(in.body.r+5.f),in.body.y+1,7,14};
        if(game.target(edge,foe) && (foe.kind==Kind::Walk || foe.kind==Kind::Fly ||
           foe.kind==Kind::Bill || foe.kind==Kind::Swim)) {
            if(auto* a=actor(foe.id)) {
                a->removeCollisionCheck();
                playSfx(SE_EMY_DOWN_SPIN,a->position,false);
            }
            game.defeat(foe);
        }
    }
    if(moves.mode==outfit::Drill)in.pound=true;
    if(!moves.freeShot())in.shoot=false;
#if TWIN_FRIENDS
    if(partner::pose.active){in.canGrab=false;in.shoot=false;
#if TWIN_BOLT_MUSHROOMS && TWIN_FRIENDS
        if(guest::visit.carried && wii_bolts::scene.turning)moves.volley=0;
#endif
    }
#endif
    if(moves.volley && !sim.motion.active) {
        if(powered) {
            in.shoot=true;in.facing=moves.volley;
            if(moves.age==15)sim.delay=0;
        } else if(p->powerup==Powerup::cFire || p->powerup==Powerup::cGold) {
            nativeVolley=moves.volley;
            reinterpret_cast<void(*)(PlayerObject*,int)>(0x00267574)(p,0);
            nativeVolley=0;
        }
    }
    // The native fire action spaces consecutive normal throws. Preserve the
    // separate spin timer. Only the actual release can bypass its delay.
    if(shot && in.shoot && !moves.volley) {
        sim.delay=0;
        if(form==outfit::Ice && !in.swimming)
            in.fromHand(releaseX,releaseY,releaseDir);
    }
    int before=sim.delay;
#if TWIN_CUBES
#if TWIN_POW_BLOCKS
    wii_pow::update(game,in,now.head);
#endif
    game.cubes(in,now.head,moves.sliding());
#endif
    sim.tick(game,in);
    if(sim.delay>before && powered) {
        playSfx(moves.volley?VolleyCast:Cast,p->position,false);
        Vec3f cast(marker.x+in.facing*9,marker.y+marker.h*.55f,game.z);
        if(moves.mode==outfit::Paddle && activeRig && form==outfit::Penguin) {
            poses::Mixer::Point tip;
            if(playback.blend.flipper(activeRig,playback.tick,tip)) {
                for(auto& ball:sim.shots) if(ball.life==124 && ball.wet && !ball.bounced) {
                    ball.handX=clamp(marker.x+in.facing*(tip.z+2.5f)-ball.body.x,-6.f,6.f);
                    ball.handY=clamp(marker.y+tip.y-ball.body.y-6.5f,-6.f,6.f);
                    cast.x=ball.drawX();cast.y=ball.drawY();
                }
            }
        }
        if(moves.volley || in.swimming)
            flakes.start({cast.x,cast.y-2.f,3.f,4.f},art::Event::Flash);
    }
    frostrender::tick(sim,game.z);
    auto& motion=sim.motion;
    float surface;
    if(waterState && sim.carrying() && game.water(in.body,surface)) {
        const bool blocked=p->isNowBgCross(BgCross::cHead) || p->isNowBgCross(BgCross::cFoot);
        const float depth=surface-in.body.y-in.body.h*.5f;
        p->speed.y=motion.buoyancy(depth,in.vy,blocked,p->key.buttonsPressed&PlayerKey::BUTTON_JUMP);
    } else motion.floating=false;
    if(motion.locked()) p->speedX=p->speed.x=0;
    const bool luigi=activeRig && activeRig->isLuigi;
    if(motion.startLift) {
        if(!in.air)p->speed.y=.3f;
        playSfx((luigi?SE_VOC_LU_MOTIAGE:SE_VOC_MA_MOTIAGE)+liftVoice,p->position,false);
        liftVoice=liftVoice==2?0:liftVoice+1;
        playSfx(LiftChirp,p->position,false);
    }
    if(motion.startThrow) {
        playSfx((luigi?SE_VOC_LU_NAGERU:SE_VOC_MA_NAGERU)+throwVoice,p->position,false);
        throwVoice=(throwVoice+1)&3;
    }
    ++frame;
}

// ScCourse::onDraw. Draw the local atlas in the translucent actor pass.
