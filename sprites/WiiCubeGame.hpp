#pragma once
// Included where the standalone Power-Ups game adapter is instantiated.
// A lifted cube has no actor. Never resolve its marker as an ActorUniqueID.
struct CubeGame : Game {
    wii_cube::Pile pile;

    u16* cell(wii_cube::Cell c) const {
        auto* layer=TileLayer::Layer1;
        if(!layer || c.x<0 || c.x>=16384 || c.depth<0 || c.depth>=8192)return nullptr;
        u32 page=0;
        auto* ptr=layer->getTilePtr(c.x,c.depth,&page);
        return page?ptr:nullptr;
    }
    void crack(const Box& b) {
        flakes.start(b,art::Event::Crack);
        playSfx(Break,Vec3f(b.x,b.y,z),false);
        burst(b);
    }
    bool live(int i,const Block& b) {
#if TWIN_POW_BLOCKS
        if(wii_pow::lifted(b))return true;
#endif
        return wii_cube::placed(b) || Game::live(i,b);
    }
    void release(int i,const Block& b,End why) {
#if TWIN_POW_BLOCKS
        if(wii_pow::lifted(b)) {
            if(why==End::Smash)wii_pow::burst(b.body,z);
            return;
        }
#endif
        if(!wii_cube::placed(b)) {
            Game::release(i,b,why);
            return;
        }
        if(why==End::Smash)crack(b.body);
    }
    void sync(int i,const Block& b) {
#if TWIN_POW_BLOCKS
        const bool pow=wii_pow::lifted(b);
#else
        constexpr bool pow=false;
#endif
        if(!pow && !wii_cube::placed(b)) {
            Game::sync(i,b);
            return;
        }
        auto& moving=sim.blocks[i];
        if(b.phase==Phase::Held && activeRig && sim.motion.active) {
            const auto& m=sim.motion;
            const float join=m.lifting()?minf(1,m.age/8.f):1.f;
            moving.body.x+=poses::horizontal(m,*activeRig,form==outfit::Penguin)*join;
        }
#if TWIN_POW_BLOCKS
        if(pow) {
            if((b.phase==Phase::Sliding && b.dy==0) || b.phase==Phase::Rest) {
                const auto body=b.body;moving={};
                wii_pow::burst(body,z);
            }
            return;
        }
#endif
        if(b.phase==Phase::Sliding && b.dy==0) {
            auto* p=actor(owner);
            if(ready(p))playSfxWhileCalled(Slide,p->getId(),Vec3f(b.body.x,b.body.y,z));
        }
        if(b.phase==Phase::Rest) {
            // Losing the active form drops the cube. Restore a stationary
            // surface only if it will not overwrite scenery or trap Mario.
            const auto grid=wii_cube::Cell::at(b.body.x,b.body.y+8);
            const auto aligned=grid.box();
            auto* to=cell(grid);
            if(to && !*to && absval(aligned.y-b.body.y)<2 && !aligned.touches(marker))
                *to=wii_cube::unit;
            else crack(b.body);
            moving={};
        }
    }
    void melt() {
        auto* mgr=ActorCollisionCheckMgr::instance();
        if(!mgr)return;
        for(auto* n=mgr->activeList.front();n;n=n->next) {
            auto* c=n->obj;
            auto* a=c?c->owner:nullptr;
            if(!a || a->layer!=layer || !a->doExecute || !a->visible)continue;
            switch(a->profileId) {
                case ProfileId::FireBallPlayer:
                case ProfileId::FireBallBros:
                case ProfileId::FireBallPakkun:break;
                default:continue;
            }
            Box box;
            if(!ready(a) || !shape(c,box))continue;
            const float side=box.x+(a->position.x<a->lastPosition.x?-1:1)*(box.r+2);
            if(pile.smash(*this,wii_cube::Cell::at(side,box.y+box.h*.5f)) ||
               pile.smash(*this,wii_cube::Cell::at(box.x,box.y-2))) {
                a->requestDelete();
                return;
            }
        }
    }
    void cubes(Player& p,bool head,bool sliding) {
        if(!wii_cube::relevant(campaign::levelKey()))return;
        melt();
        for(int i=0;i<maxBlocks;++i) {
            const auto& b=sim.blocks[i];
            if(pile.shoot(*this,b))sim.finish(*this,i,End::Smash);
        }
        pile.touch(*this,sim,p,head,sliding);
    }
};
