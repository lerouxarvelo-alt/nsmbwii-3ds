#pragma once
#include "Satchel.hpp"
#if TWIN_PANELS || TWIN_BLAST
#include "HouseAwards.hpp"
#endif
static void recordPosition();
static bool ringComplete,startStar,bag;
static u8 itemCursor,bagError,prizeText;
static int lastPrize;

mw_bl(0x00281290)
void ringPrize(const ItemMgr* mgr,const Vec3f& pos,u32 type,s8 player){
    if(wii&&returning&&encounters::arena(stage)){
        ringComplete=true;
        trace("all red coins",levelKey(),type,player);
    }
    mgr->createItemRedRing(pos,type,player);
}
static void startPower(PlayerObject* player){
    if(!startStar||!wii||!returning||!player||player->isInDemo||player->isChangeActive||
        player->isStatus(PlayerStatus::cInsideDokan)||player->isStatus(PlayerStatus::cStopExecute))return;
    startStar=false;
    reinterpret_cast<void(*)(PlayerObject*,int,int)>(0x0027BF4C)(player,0,600);
    trace("map star",levelKey());
}
static void reserveStar(){
    auto& r=record();
    startStar=satchel::hasStar(r)&&collectibleCourse(stage);
    if(startStar){r.events[satchel::starIndex]=0;commit();}
}
static void arrivalBonus(Record& r,PlayerStateData* ps,bool won){
    lastPrize=satchel::landReward(r,world,stage,ringComplete,won);
#if TWIN_PANELS || TWIN_BLAST
    if(awards.ready){
        unsigned lives=0;
        lastPrize=awards.finish(r,levelKey(),won,lives);
        if(lives&&ps)ps->players[0].lifeCount=bound(int(ps->players[0].lifeCount)+int(lives),0,1110);
        trace("house stock",levelKey(),won,lastPrize,lives);
    }else
#endif
    if(house(stage)&&ps){
        // Native minigames drop an award directly into the player's one
        // reserve slot. Move new stock into the Wii map inventory instead.
        unsigned given=ps->inventoryItems[0];
        // Gold reports a chest clear even if the reserve was already a
        // Star. Exiting through the same room's door is not a clear.
        const bool star=satchel::isStarHouse(world,stage);
        if((star&&won)||(!star&&given!=r.extra&&given<9)){
            int prize=star?int(satchel::Star):satchel::fromReserve(given,0);
            if(prize>=0) {
                satchel::grant(r,prize);
                lastPrize=prize;
                ps->inventoryItems[0]=r.extra;
                giveOutfit(r);
            }
        }
    }
    if(lastPrize>=0){prizeText=105;trace("got items",stage,lastPrize,r.stock[lastPrize]);}
    ringComplete=startStar=false;
}
static bool stockInput(const Pad& p){
    if(!bag) {
        if(!(p.hit&X))return false;
        bag=true;bagError=0;feedback(0x01000427);return true;
    }
    if(bagError)--bagError;
    if((p.hit&(B|X))||(p.tap&&(p.x<32||p.x>=288||p.y<68||p.y>=174))){
        bag=false;feedback(0x01000429);return true;
    }
    int step=(p.hit&Right?1:0)-(p.hit&Left?1:0);
    if(p.hit&(Up|Down))step+=4;
    if(step){itemCursor=(itemCursor+step+8)%8;feedback(0x010003f8);}
    if(p.tap)itemCursor=bound((p.x-32)/64,0,3)+(p.y>=121?4:0);
    if(p.tap||(p.hit&A)){
        if(itemCursor==7){bag=false;feedback(0x01000429);return true;}
        auto* ps=players();
        if(!ps)return true;
        auto& r=record();
        if(!satchel::use(r,itemCursor,itemCursor<2||itemCursor>4||customSuit(itemCursor-1))){
            feedback(0x01000439);bagError=36;return true;
        }
        ps->players[0].powerup=Powerup(r.ordinary);
        giveOutfit(r);
        feedback(0x0100043a);
        trace("map item",itemCursor,r.stock[itemCursor],r.ordinary,r.costume);
        recordPosition();
        bag=false;
    }
    return true;
}
static void stockDraw(Panes& p){
    p.show("WiyBagDim",bag);
    p.show("WiyBag",bag);
    auto* cursor=p.l->getPane("WiyBagFocus");
    auto* prize=p.l->getPane("WiyBonus");
    if(bag) {
        p.blit(cursor,32+64*(itemCursor%4),68+53*(itemCursor/4),bagError?64:0,132,64,52,64,52,256,256);
    }else p.show(cursor,false);
    if(prizeText&&!bag){
        int which=lastPrize==satchel::Mushroom&&encounters::arena(stage)?0:1;
        p.blit(prize,63,194,0,186+34*which,194,32,194,32,256,256);
    }else p.show(prize,false);
    for(int i=0;i<7;++i){
        int n=record().stock[i];
        for(int j=0;j<2;++j){
            auto* b=p.numbered("WiyCount",i*2+j);
            if(bag)p.blit(b,49+i%4*64+j*13,97+i/4*53,20*(j?n%10:n/10),0,20,23,15,19);
            else p.show(b,false);
        }
    }
}
