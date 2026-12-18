#pragma once
#include "WiiFruit.hpp"
#include "course/SmallScoreMgr.h"

namespace riding {
static Diet currentDiet(Powerup power,outfit::Form suit) {
    switch(power) {
    case Powerup::cSmall:case Powerup::cMini:return Diet::Small;
    case Powerup::cSuper:return Diet::Super;
    case Powerup::cFire:
        if(suit==outfit::Plain)return Diet::Fire;
        if(suit==outfit::Ice)return Diet::Ice;
        break;
    default:break;
    }
    return Diet::Full;
}

static outfit::Form prizeForm(EggPrize prize) {
    if(prize==EggPrize::Ice && TWIN_ICE)return outfit::Ice;
    if(prize==EggPrize::Propeller && TWIN_PROPELLER)return outfit::Propeller;
    return outfit::Plain;
}

struct Orchard {
    FruitBook book;
    ItemModel fruit[6],reward;
    unsigned step;
    float eggX,eggY,dy;
    EggPrize contents;

    static void fetch(ResourceMgr* mgr) {
        if(!FruitBook::available(campaign::levelKey()))return;
        ItemModel::load(mgr,"WiiBerry","Item/WiiBerry");
        ItemModel::load(mgr,"WiiPrize","Item/WiiPrize");
    }
    static void unload(ResourceMgr* mgr) {
        ItemModel::release(mgr,"WiiBerry");
        ItemModel::release(mgr,"WiiPrize");
    }
    void clear() {
        for(auto& m:fruit)m.clear();
        reward.clear();
        book={};step=0;
    }

    bool probe(const ice::Box& test,ice::Target& out)const {
        auto* stage=StageInfo::instance();
        return stage && book.find(campaign::levelKey(),stage->area,test,out);
    }
    void accept(int handle,const Rider& ride) {
        unsigned note=book.eat(handle);
        award(note,ride,handle);
    }
#if TWIN_POKEY
    void pokey(unsigned count,const Rider& ride) {
        if(!count)return;
        unsigned notes=book.chain+count;
        book.chain=notes%5;
        award(notes>=5?5:notes,ride,wii_pokey::Meal::token);
    }
#endif
    void award(unsigned note,const Rider& ride,int handle) {
        if(!note)return;
        const Vec3f where(ride.x,ride.y+40,game.z);
        playSfx(sound::Berry1+note-1,where,false);
        // The source popup IDs are 8 through 12 and confer no points.
        showBerry(SmallScoreMgr::instance(),where,PointGetTop::DISPLAY_RED_1,note);
#ifdef TWIN_DEBUG
        campaign::trace("berry",note,handle-FruitBook::base,unsigned(ride.x),unsigned(-ride.y));
#endif
        if(note!=5)return;
        auto* players=PlayerMgr::instance();
        auto* rider=players?players->getPlayer(0):nullptr;
        if(!rider)return;
        contents=berryPrize(currentDiet(rider->powerup,form));
        step=1;
        eggX=ride.x-13*ride.dir;
        eggY=ride.y+10;
        dy=2.6f;
        playSfx(sound::Reward,where,false);
    }
    void tick(PlayerObject* p,const Rider& ride) {
        if(!FruitBook::available(campaign::levelKey()))return;
        // Contact with the rider alone does not pluck fruit.
        (void)ride;
        (void)p;
        if(!step)return;
        ++step;
        if(step<26) {
            const float bottom=eggY+dy-7;
            if(dy<0 && game.tile(eggX,bottom)==ice::Tile::Solid)dy=0;
            else {eggY+=dy;dy-=.17f;}
            return;
        }
        step=0;
        auto* mgr=ItemMgr::instance();
        if(!mgr)return;
        // Use normal Gold item actors and their own collection logic.
        const auto special=prizeForm(contents);
        const auto type=contents==EggPrize::Mushroom ? ItemType::cKinoko :
                       (contents==EggPrize::Fire || special!=outfit::Plain)
                         ? ItemType::cFlower : ItemType::c1UpKinoko;
        constexpr auto jump=ItemBase::SpawnBehavior::cJumpUpOppositeDir;
        Vec3f at(eggX,eggY,game.z);
        auto* prize=mgr->createItem(at,s64(unsigned(jump))<<24,type);
        if(prize) {
            // Never attach a tag to cargo, a previous flower or a reserve
            // release. Only the just-created egg prize qualifies.
            if(special!=outfit::Plain && stockEnabled()) {
                const int id=prize->getId().getValue();
                pocket.forget(id);
                for(auto& t:pocket.falling)if(t.form==outfit::Plain) {
                    t={id,special};
                    break;
                }
            }
            playSfx(sound::Hatch,at,false);
        }
#ifdef TWIN_DEBUG
        campaign::trace("berry-reward",unsigned(contents),prize!=nullptr,unsigned(eggX),unsigned(-eggY));
#endif
    }
    static void transform(Mtx34& m,const short* pose,float x,float y,float z) {
        for(int j=0;j<3;++j)
            for(int k=0;k<4;++k)
                m.rows[j][k]=pose[4*j+k]*(k==3?1.f/256:1.f/4096);
        m.rows[0][3]+=x;m.rows[1][3]+=y;m.rows[2][3]+=z;
    }
    void draw(unsigned key,const Rider& ride,float x,float z) {
        auto* area=StageInfo::instance();
        if(!area || !FruitBook::available(key))return;
        unsigned shown=0;
        for(unsigned i=0;i<FruitBook::count;++i) {
            const auto& q=berries[i];
            if(q.key!=key || q.area!=area->area || book.eaten[i])continue;
            float px=q.x,py=-float(q.y);
            if(ride.cargo && ride.captured.id==FruitBook::id(i)) {
                if(!ride.visible)continue;
                px+=ride.offsetX;py+=ride.offsetY;
            }
            if(ice::absval(x-px)>240)continue;
            if(shown==sizeof(fruit)/sizeof(fruit[0]))break;
            auto& m=fruit[shown++];
            if(!m.prepare("WiiBerry",WiiBerrySize,WiiBerryCount))break;
            Mtx34 matrix;
            transform(matrix,fruitIdle[(frame+i*11)%60],px,py,z+5);
            m.submit(matrix);
        }
        if(step && reward.prepare("WiiPrize",WiiPrizeSize,WiiPrizeCount)) {
            Mtx34 matrix;
            transform(matrix,eggs[31+(step%30)],eggX,eggY,z+3);
            reward.submit(matrix,.8f);
        }
    }
};
} // namespace riding
