#pragma once
static void displayForm(PlayerObject* p) {
    if(!activeRig)return;
    Form visible=outfit::Plain;
    if(activeRig->curPowerupId==Powerup::cFire) {
        visible=form;
        if(form==outfit::Plain && blinkTicks && p->powerup!=Powerup::cFire)
            visible=blink;
    }
    wardrobe.equip(p,visible);
}

// PlayerModel::update has already evaluated and blended the native tracks.
// Pose only this rig before the renderer computes the skinning matrices.
mw_bl(0x00243E08)
void iceBody(AnimBlendingCalcRatio* blend,SkeletalModelWrapper* body) {
    blend->applyTo(body);
    if(!session){mapBody(blend,body);return;}
    if(session && activeRig && &activeRig->blendCalc==blend) {
        auto* p=PlayerMgr::instance()?PlayerMgr::instance()->getPlayer(0):nullptr;
        if(!p || &p->key!=controls || p->modelMgr.model!=activeRig || !ready(p) || p->getId().getValue()!=owner)return;
        displayForm(p);
        if(!poseReady(*activeRig,body)) {playback.blend.clear();return;}
        wardrobe.fit(*activeRig,*body);
#if TWIN_MOUNT
        if(riding::goal.hopping()) {
            riding::goal.hop(*activeRig,*body);
            playback.blend.clear();
            return;
        }
        if((!scripted || riding::presenting()) && riding::mount.mounted()) {
            riding::mount.pose.applyRider(*activeRig,*body);
            playback.blend.clear();
            return;
        }
#endif
        // Leave the original death animation and its root motion intact.
        if(departing)return;
        auto& rig=*activeRig;
        auto anim=rig.currAnimId;
        unsigned at=playback.phase(anim);
        if((rig.curPowerupId!=Powerup::cFire && form!=outfit::Plain) || rig.curPowerupId==Powerup::cMega) {
            playback.blend.clear();
            return;
        }
        outfit::Stage action=poses::Native;
#if TWIN_COMPANIONS || TWIN_FRIENDS
        if(!scripted && partner::pose.active) {
            poses::apply(partner::pose,rig,*body,form==outfit::Penguin);
            auto& m=partner::pose;
            action=m.throwing()?poses::Throw:m.lifting()?poses::Lift:
                   m.action==Act::Walk?poses::WalkBlock:poses::Hold;
#if TWIN_FRIENDS && TWIN_BOLT_MUSHROOMS
            // Compose the screw yaw on the held pose's root. The lift track
            // still owns the arms and hands, as it does on solid ground.
            if(guest::visit.carried && wii_bolts::scene.turning && moves.turn)
                outfit::pose(moves,rig,*body,{nullptr,0,action});
#endif
        } else
#endif
        if(!scripted && sim.motion.active) {
            poses::apply(sim.motion,rig,*body,form==outfit::Penguin);
            auto& m=sim.motion;
            action=m.throwing()?poses::Throw:m.lifting()?poses::Lift:
                   m.action==Act::Walk?poses::WalkBlock:poses::Hold;
        } else {
            auto pose=outfit::choose(moves,anim,at,scripted,inPipe,airborne);
            action=pose.stage;
            outfit::pose(moves,rig,*body,pose);
        }
        playback.settle(action,rig,*body);
        if(form==outfit::Propeller && clearance.drop>0) {
            int root=rig.boneIdxs[7];
            if(root>=0 && root<22) {
                Mtx34 m;
                body->getBoneLocalTransformMatrix(m,root);
                m.rows[1][3]-=clearance.offset();
                body->setBoneLocalTransformMatrix(root,m);
            }
        }
    }
}
