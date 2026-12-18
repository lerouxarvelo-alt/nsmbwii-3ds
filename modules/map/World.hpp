#pragma once
#include "Travel.hpp"
#include "MapEvents.hpp"
#if TWIN_UNLOCKS
#include "Unlock.hpp"
#endif
static encounters::Scene patrol;
static int danger;

static unsigned mapFrames;
#if TWIN_CAMERA
static bool overhead;
#endif
static bool warp,returning;
static u8 focus,errorTimer,enterDelay,nextRegion,ripple;
static u8 activeWorld;
static u8 checkpointWorld,checkpointStage;
static Trip trip;
static int viewX,viewY;
static Record& record(){return journal.slots[profile];}
#if TWIN_ROUTE_EVENTS
#include "RouteEvents.hpp"
#if TWIN_MAP_GROWTH
#include "MapGrowth.hpp"
#endif
#endif
static bool redOn(){return record().events[10]!=0;}
#if TWIN_SWITCH_EVENTS
#include "SwitchPress.hpp"
#endif
static void takeOutfit(Record&);
static void giveOutfit(const Record&);
static PlayerStateData* players(){
    auto* level=mem<LevelPlayerStateData*>(0x5e7158);
    return level?&level->data:nullptr;
}
#if TWIN_AVATARS
#include "Walker.hpp"
#endif
#if TWIN_SCENERY_MOTION
#include "Surface.hpp"
#endif
#if TWIN_MAP_ACTION_DETAIL
#include "ActorDetail.hpp"
#endif
#if TWIN_GRASSLAND
#include "Flight.hpp"
#endif
static void releaseMapTextures(){
#if TWIN_MAP_ACTION_DETAIL
    actor_detail::release();
#endif
#if TWIN_SCENERY_MOTION
    ripples::release();
#endif
#if TWIN_AVATARS
    walker::release();
#endif
#if TWIN_LANDSCAPES
    landscape::release();
#endif
}
static void feedback(u32 id){
    playSfx(id,Vec2f(0,0),false);
}
#if TWIN_STOCK
#include "StockGame.hpp"
#else
static bool ringComplete,startStar,bag;
static u8 itemCursor,bagError,prizeText;
static void reserveStar(){}
static void arrivalBonus(Record&,PlayerStateData*,bool){}
static void startPower(PlayerObject*){}
static bool stockInput(const Pad&){return false;}
static void stockDraw(Panes&){}
#endif
#if TWIN_MILESTONES
#include "Milestones.hpp"
#endif
#if TWIN_COIN_HUNT
#include "CoinScreen.hpp"
#endif
#if TWIN_CREDITS
#include "CreditScreen.hpp"
#endif
static void numbers(Panes& p){
#if TWIN_CREDITS
    if(staff::screen(p))return;
#endif
    if(!returning){
        if(!p.l->getPane("T_WorldName_00"))return;
        for(int i=0;i<3;++i){
            auto& r=journal.slots[i];
            if(!r.active)continue;
            wchar_t name[]=L"WORLD １";
            name[6]=wchar_t(0xff10+r.world);
            char tag[]="T_WorldName_00",shadow[]="T_WorldNameS_00";
            tag[13]+=i;shadow[14]+=i;
            p.text(tag,name);p.text(shadow,name);
        }
        return;
    }
    wchar_t line[]=L"WORLD １-１";
    line[6]=wchar_t(0xff10+stageWorld());
    line[8]=stage<10?wchar_t(0xff10+stage):(stage==Tower?L'T':stage==Castle?L'C':
            stage==Ghost?L'G':stage==Ship?L'A':stage==Canon?L'W':house(stage)?L'H':L'!');
#if TWIN_COIN_HUNT
    if(stage==hunt::file){
        wchar_t label[]=L"COINS  ";
        for(int i=0;i<6;++i)line[i]=label[i];
        line[6]=wchar_t(0xff10+stageWorld());
        line[7]=0;
    }
#endif
#if TWIN_CREDITS
    if(staff::active)staff::label(line);
#endif
    if(p.l->layout.layoutSize.x==320.f) {
        if(p.l->getPane("N_World_00")){
            p.text("T_World_00",line);p.text("T_WorldS_00",line);
        }
    }else if(p.l->getPane("N_CInWorldAll_00")){
        p.text("T_CInWorld_00",line);p.text("T_CInWorldS_00",line);
    }
}
static bool same(const char* a,const char* b){
    while(*a&&*a==*b){++a;++b;}return *a==*b;
}
mw_bl(0x0038c260)
void* layoutPath(void* out,const char* format,const char* name){
    char buf[]="WiiWorld01";
#if TWIN_CREDITS
    if(wii&&staff::active&&name&&same(name,"PlaySceneInfoMeter")){
        name="WiiScores";
        trace("credit board");
    }
#endif
    if(wii&&name&&ScCourseSelect::instance){
#if TWIN_CINEMA
        if(movie::active()){
            if(same(name,"MapSceneTop"))name="WiiMovie";
            else if(same(name,"CourseSelect"))name="WiiStory";
        }else
#endif
        if(same(name,"MapSceneTop")){
            if(auto* ps=players();ps&&ps->players[0].playerID==1){
                const char* other="Luigi";
                for(int i=0;i<5;++i)buf[3+i]=other[i];
            }
            buf[9]='0'+world;
            name=buf;
            activeWorld=world;
        }else if(same(name,"CourseSelect"))name="WiiBoard";
    }
    return reinterpret_cast<void*(*)(void*,const char*,const char*)>(0x106cc0)(out,format,name);
}
static void savePlayer(Record& r){
    if(auto* ps=players()){
        r.score=ps->score;r.coins=ps->curCoinCount;
        r.lives=ps->players[0].lifeCount;r.ordinary=(u8)ps->players[0].powerup;r.extra=ps->inventoryItems[0];
    }
    takeOutfit(r);
}
static void recordPosition(){
    auto& r=record();
    r.world=world;r.node=focus;r.active=1;
    r.events[world]=focus;
    savePlayer(r);
    commit();
}
#if TWIN_VINE_EVENTS
#include "VineEvents.hpp"
#endif
static void place(){
    const auto& g=land(world);
    int i=indexOf(g,focus);
    if(i<0){focus=resumeAt(record(),world);i=indexOf(g,focus);}
    trip.reset(stop(g,i));
}
static void camera(){
    auto& g=land(world);
    int x=trip.x,y=trip.y;
#if TWIN_TRANSIT
    transit::camera(trip,x,y);
#endif
#if TWIN_UNLOCKS
    if(reveal.visible()){
        auto look=reveal.aim({x,y});
        x=look.x;y=look.y;
    }
#endif
#if TWIN_CAMERA
#if TWIN_MAP_ARRIVAL
    if(arrival::state.live)x=arrival::pixel(arrival::state.camera().center);
    if(world==1&&arrival::chase.live)x=arrival::pixel(arrival::chase.camera().center);
#endif
    framing::lens.aim(x,y);
#if TWIN_GRASSLAND
    // Keep visibility checks and moving light masks on the same window as the lens.
    if(world==1
#if TWIN_MAP_ARRIVAL
       && !arrival::state.live && !arrival::chase.live
#endif
    )
        x=int(framing::lens.detached()?framing::lens.panCenter():framing::Lens::center(float(x)));
#endif
#endif
    viewX=bound(x-200,0,int(g.width)-400);
    viewY=bound(y-139,0,int(g.height)-240);
}

#if TWIN_FRIENDS
#include "GuestRequests.hpp"
#include "FriendMap.hpp"
#endif
#if TWIN_MAP_AUDIO
#include "MapSound.hpp"
#endif
static void arrive(){
    releaseMapTextures();
#if TWIN_HOUSE_EVENTS
    village::leaving={};
#endif
#if TWIN_FRIENDS
    bool helpScene=false;
    friends::freshHouse=false;
#endif
#if TWIN_CINEMA
    if(movie::departing){
        movie::release();
        if(movie::pending!=movie::None){
            movie::prepare(movie::pending);
            movie::pending=movie::None;
            if(!movie::active()){
                nextRegion=movie::destination?movie::destination:world;
                movie::resetSeries();
            }
        }
    }
#endif
#if TWIN_SWITCH_EVENTS
    switch_press::reset();
#endif
#if TWIN_VINE_EVENTS
    vine_events::reset();
#endif
#if TWIN_ROUTE_EVENTS
    route_events::reset();
#endif
    auto& r=record();
    auto* g=state();
    auto* ps=players();
#if TWIN_MILESTONES
    milestones::reset(r,world);
#endif
    bag=false;bagError=prizeText=0;
#if TWIN_GRASSLAND
    fleet_motion::sendoff=false;
#endif
    mapFrames=0;danger=0;warp=false;enterDelay=errorTimer=ripple=0;
#if TWIN_MAP_ARRIVAL
    arrival::chase={};
#endif
#if TWIN_UNLOCKS
    reveal.clear();
#endif
    auto result=g->courseExitState;
    trace("arrive",levelKey(),(unsigned)result,g->_14,g->_18);
    if(ps)trace("lives",ps->players[0].lifeCount,unsigned(ps->players[0].powerup),ps->score,ps->curCoinCount);
#if TWIN_CREDITS
    if(returning&&staff::active&&stage==staff::course){
        staff::end(r);
        if(ps){
            ps->score=r.score;ps->curCoinCount=r.coins;
            ps->players[0].lifeCount=r.lives?r.lives:5;
            ps->players[0].powerup=Powerup(r.ordinary);
            ps->inventoryItems[0]=r.extra;
            ps->checkPointData.clear();
        }
        giveOutfit(r);
        checkpointWorld=checkpointStage=0;
        stage=focus;
        commit();
        returning=false;
    }
#endif
    if(returning){
        bool cleared=result==GameState::CourseExitState::cClear;
#if TWIN_RESCUE
        if(encounters::arena(stage)&&!ringComplete)cleared=false;
#endif
#if TWIN_HOUSE_EVENTS
        if(result==GameState::CourseExitState::cFail && ps &&
           (ps->players[0].lifeCount==0 || (r.lives==1 && ps->players[0].lifeCount==5)))
            village::continueGame(r,world);
        if(cleared)village::leaving.begin(world,stage,friends::visit.rewardRoom,friends::house(r,world));
#endif
        arrivalBonus(r,ps,cleared);
#if TWIN_FRIENDS
        if(friends::visit.rewardRoom){
            friends::complete(r,world,stage,cleared);
            trace("start house",levelKey(),cleared,friends::house(r,world));
            checkpointWorld=checkpointStage=0;
            stage=focus;
        }else
#endif
#if TWIN_COIN_HUNT
        if(stage==hunt::file){
            hunt::arrive(r,ps,cleared,g->levelCoinCounts[0][0],g->missCounts[0][0]);
            if(cleared)checkpointWorld=checkpointStage=0;
            stage=focus;
        }else
#endif
        {
        r.misses[world-1][stage]=g->missCounts[0][0];
        if(cleared) {
            r.best[world-1][stage]=g->levelCoinCounts[0][0];
            auto& flags=r.flags[world-1][stage];
            const u8 previous=flags;
#if TWIN_UNLOCKS
            unsigned before=opening::available(r,world);
#endif
            flags|=g->_14?Alternate:Normal;
            if(ps&&mainCourse(stage))for(int i=0;i<3;i++)if(ps->collectionCoins[i]>=0)flags|=4u<<i;
#if TWIN_MILESTONES
            if(mainCourse(stage))milestones::report.end(r,world);
#endif
            trace("clear",levelKey(),previous,flags);
            if((previous&3)!=(flags&3)){
                ripple=110;
#if TWIN_GRASSLAND
                fleet_motion::sendoff=world==1&&stage==Castle&&!(previous&3);
#endif
#if TWIN_MAP_ARRIVAL
                arrival::chase.begin(world,stage==Tower,previous,flags,(r.flags[0][Castle]&3)!=0);
#endif
#if TWIN_ROUTE_EVENTS
                route_events::begin(previous,flags);
#endif
#if TWIN_UNLOCKS
                reveal.begin(r,world,stage,before);
                trace("new paths",world,stage,reveal.newly,reveal.count);
#endif
            }
#if TWIN_VINE_EVENTS
            vine_events::completed(r);
#endif
            encounters::done(r,world,stage);
#if TWIN_FRIENDS
            if(mainCourse(stage)){
                helpScene=world==1&&stage==3&&!(previous&3);
                int lives=friends::complete(r,world,stage,true);
                if(lives){
                    if(ps){
                        ps->players[0].lifeCount=bound(int(ps->players[0].lifeCount)+lives,0,1110);
                        ps->score+=4000*friends::visit.fireworks();
                    }
                    trace("toad safe",levelKey(),lives,friends::visit.fireworks(),friends::house(r,world));
                }else friends::schedule(r,world,stage);
            }
#endif
            if(encounters::arena(stage)){
                ripple=110;
            }
            if(stage==finish(world)||stage==Canon){
                int region=stage==Canon?warpTarget(world):world+1;
                if(!(previous&Normal)&&region>0&&region<=9&&accessible(r,region))nextRegion=region;
            }
            checkpointWorld=checkpointStage=0;
        }
        }
        recordPosition();
#if TWIN_ENDING
        if(cleared&&world==8&&stage==Castle){
            movie::prepare(movie::Rescue);
            if(movie::active()){
                movie::destination=nextRegion?nextRegion:world;
                nextRegion=0;
            }
        }
#endif
        returning=false;
    }else {
#if TWIN_COIN_HUNT
        hunt::choice={};
#endif
        if(nextRegion){
            world=nextRegion;nextRegion=0;
            focus=resumeAt(r,world);
            recordPosition();
        }else{
            world=r.active&&accessible(r,r.world)?r.world:1;
            focus=resumeAt(r,world);
            if(r.active&&ps){
                ps->score=r.score;ps->curCoinCount=r.coins;
                ps->players[0].lifeCount=r.lives?r.lives:5;
                ps->players[0].powerup=Powerup(r.ordinary);
                ps->inventoryItems[0]=r.extra;
            }
            giveOutfit(r);
        }
        stage=focus;
    }
    g->curMode=0;g->curWorldID=0;g->curCourseSelectNodeID=0;
    g->courseExitState=GameState::CourseExitState::cInCourse;
#if TWIN_CAMERA
    framing::lens.reset();
#endif
#if TWIN_LANDSCAPES
#if TWIN_CINEMA
    if(!movie::active())
#endif
    {
        auto& area=land(world);
        landscape::load(world,area.width,area.height);
#if TWIN_SCENERY_MOTION
        if(landscape::pixels)ripples::load(world,area.width,area.height);
#endif
    }
#endif
#if TWIN_MAP_ACTION_DETAIL
#if TWIN_CINEMA
    if(!movie::active())
#endif
    actor_detail::load(world);
#endif
#if TWIN_MAP_ARRIVAL
    arrival::state.begin(world,focus,
#if TWIN_CINEMA
                         movie::active()
#else
                         false
#endif
                         );
#endif
    place();camera();
#if TWIN_FRIENDS
    friends::visit={};
    friends::reset();
    if(helpScene)friend_intro::begin();
    if(friends::freshHouse)friends::begin();
#endif
#if TWIN_GRASSLAND
    patrol.watch.reset(trip.x>=710);
#endif
    patrol.step(r,world,0);
}
mw_bl(0x002f7ea4)
void onMap(void* self){
    if(wii)arrive();
    reinterpret_cast<void(*)(void*)>(0x2f77a0)(self);
}
// Last call in Gold ScCourseSelect::onDelete, after it has cleared
// ScCourseSelect::instance and torn down the map views. The GPU can
// still sample these textures throughout the preceding iris and fade.
// Free only when launching a course, before Gold reserves AreaHeap.
mw_bl(0x002f84d4)
void finishMap(void* task){
    reinterpret_cast<void(*)(void*)>(0x28bb6c)(task);
    if(wii&&returning)releaseMapTextures();
}
static void changeWorld(int w){
    if(!accessible(record(),w)){
#if TWIN_MILESTONES
        milestones::locked(0,0);
#endif
        errorTimer=90;feedback(0x010003fc);return;
    }
    if(w==world){nextRegion=0;return;}
    nextRegion=w;warp=true;
    feedback(0x0100041c);
    recordPosition();
    reinterpret_cast<void(*)(int,int,int,int,int,int)>(0x484034)(18,4,4,0,1,0);
}
static void embark(){
#if TWIN_SCENERY_MOTION
    ripples::freeze();
#endif
    auto* g=state();
    g->curMode=0;g->curWorldID=0;g->curCourseSelectNodeID=0;
    // All Wii stages use the native 1-1 entry as a short-lived host.
    // Swap the progress bits on each launch, including a return to a stage.
#if TWIN_FRIENDS
    friends::prepare(record(),world,stage,!focus);
#endif
    const auto fileWorld=stageWorld();
    const auto f=record().flags[fileWorld-1][stage];
    auto& cc=g->collectionCoins.starCoins;
    cc.statusFlags[0]=collectibleCourse(stage)?(f&Coins)>>2:0;
    cc.count=unsigned(bool(f&4))+unsigned(bool(f&8))+unsigned(bool(f&16));
    g->courseFlags[0].flags[0].value=(f&3)?1:0;
    g->_14=0;g->_18=0;
    g->levelCoinCounts[0][0]=record().best[fileWorld-1][stage];
    g->missCounts[0][0]=record().misses[fileWorld-1][stage];
    if(auto* ps=players()){
        // Different entrances never inherit a restart point from the other route.
        const int entrance=focus==25&&stage==Castle?25:stage;
        if(checkpointWorld!=fileWorld||checkpointStage!=entrance)ps->checkPointData.clear();
        checkpointWorld=fileWorld;checkpointStage=entrance;
    }
    ringComplete=false;
#if TWIN_PANELS || TWIN_BLAST
    awards.begin(house(stage)?levelKey():0);
#endif
    reserveStar();
    returning=true;warp=true;
    trace("enter",levelKey(),g->curWorldID,g->curCourseSelectNodeID,mapFrames);
    reinterpret_cast<void(*)(void*)>(0x2b435c)(mem<void*>(0x5e5fc0));
}
static void quitMap(){
    warp=true;
    recordPosition();
    feedback(0x010003fc);
    reinterpret_cast<void(*)(void*)>(0x2b5138)(mem<void*>(0x5e5fc0));
}
static void chooseStop(int s){
    if(!unlocked(record(),world,s)){
#if TWIN_MILESTONES
        milestones::locked(world,s);
#endif
        errorTimer=106;feedback(0x010003fc);return;
    }
    if(s!=focus){
        if(trip.plan(record(),world,focus,s)
#if TWIN_VINE_EVENTS
            ||vine_events::detour(record(),s)
#endif
        )feedback(0x010003f8);
        return;
    }
    if(!s){
#if TWIN_FRIENDS
        if(int bonus=friends::houseStage(friends::gift())){
            stage=u8(bonus);
            feedback(0x0100041d);enterDelay=18;
        }
#endif
        return;
    }
    if(s==Switch){
        record().events[10]^=1;
#if TWIN_SWITCH_EVENTS
        switch_press::begin();
#endif
#if TWIN_MAP_AUDIO
        feedback(wii_ambient::MapSwitch);
#else
        feedback(0x01000458);
#endif
        ripple=70;
#if TWIN_UNLOCKS
        reveal.begin(record(),world,Switch,opening::available(record(),world));
#endif
        recordPosition();return;
    }
#if TWIN_HOUSE_EVENTS
    if(village::used(record(),world,s))return;
#endif
    stage=courseOf(s);
    feedback(0x0100041d);enterDelay=18;
}
#if TWIN_GRASSLAND
#include "RouteBoard.hpp"
#endif
static void mapInput(){
    ++mapFrames;
#if TWIN_HOUSE_EVENTS && WII_MAP_SOUNDS
    if(village::leaving.tick(mapFrames)==0)feedback(wii_ambient::HouseAway);
#endif
    Pad p=poll();
#if TWIN_CAMERA
    overhead=(p.hold&Select)!=0;
#endif
    if(auto* pad=controller()){
        at<u32>(pad,4)=at<u32>(pad,8)=at<u32>(pad,12)=at<u32>(pad,0x110)=0;
        at<u32>(pad,16)=0;
    }
    // Gold also reads a translated map pad. Polling only the global HID
    // device leaves native A and D-pad events alive behind our board.
    // 2cf3b4 reads bit 0 at +12, 2cf220 and 2d0c84 read directions at +8.
    mem<u32>(0x69e7b8)=0;
    mem<u32>(0x69e7bc)=0;
    mem<u8>(0x6a355c)=0;
#if TWIN_CINEMA
    if(movie::active()){
        if(movie::finished(mapFrames,p)){
            const unsigned id=movie::current();
            trace("movie end",id,movie::cursor,mapFrames,movie::failed);
            movie::close();
            movie::departing=true;
#if TWIN_ENDING
            if(id==movie::Rescue&&!movie::failed){
                movie::pending=movie::After;
#if TWIN_CREDITS
                staff::start(record());
                if(auto* ps=players())staff::local=ps->players[0].playerID==1;
                stage=staff::course;
                nextRegion=0;
                embark();
                return;
#else
                nextRegion=world;
#endif
            }else
#endif
            {
                nextRegion=movie::destination?movie::destination:world;
                movie::resetSeries();
            }
            warp=true;
            recordPosition();
            reinterpret_cast<void(*)(int,int,int,int,int,int)>(0x484034)(18,4,4,0,1,0);
        }
        return;
    }
#endif
    if(warp||mapFrames<65)return;
#if TWIN_MILESTONES
    milestones::play(mapFrames,nextRegion!=0);
#endif
#if TWIN_MUSIC
    if(mapFrames==84&&!nextRegion)wii_music::ensureMapSong(world);
#endif
#if TWIN_MAP_AUDIO
    map_sound::tick();
#endif
#if TWIN_MAP_ARRIVAL
    // Run only on the first tower victory. The existing reveal and its
    // cues resume at tick zero after the camera returns, including on skip.
    if(world==1&&arrival::chase.advance((p.hit&(A|B|Start))||p.tap,p.hold&(A|B|Start))){
#if TWIN_MAP_AUDIO && WII_LARRY_SOUNDS
        const auto& c=arrival::chase;
        if(!c.cut&&(c.age==c.emerge||c.age==c.first+c.flight||c.age==c.second+c.flight))
            feedback(wii_ambient::LarryLand);
#endif
        camera();return;
    }
    if(arrival::state.advance(mapFrames,(p.hit&(A|B|Start))||p.tap,p.hold&(A|B|Start))){
#if TWIN_MAP_AUDIO
        if(arrival::state.live&&!arrival::state.skip){
            unsigned t=arrival::state.age;
#if WII_LARRY_SOUNDS
            if(t==271)feedback(wii_ambient::LarryLand);
#endif
            if((t%12)==2){
                auto hero=arrival::state.player();
                auto* ps=players();
                if(hero.visible&&hero.walk)feedback(map_sound::shoe(map_sound::Dirt,ps&&ps->players[0].playerID==1,false));
            }
        }
#endif
        camera();return;
    }
#endif
#if TWIN_VINE_EVENTS
    if(vine_events::handle(p))return;
#endif
#if TWIN_ROUTE_EVENTS
    if(p.hit||p.tap)route_events::reset();
#endif
#if TWIN_FRIENDS
    if(friends::update(p.hit||p.tap))return;
#endif
    if(prizeText)--prizeText;
    if(errorTimer)--errorTimer;
    if(danger){
        if(!--danger)embark();
        return;
    }
#if TWIN_GRASSLAND
    int nx=-1,ny=-1;
    if(world==1&&trip.active){
        const int leg=trip.legs[trip.cursor];
        const auto& edge=links[absInt(leg)-1];
        const int next=leg>0?trip.point+1:edge.len-2-trip.point;
        if(next>=0&&next<edge.len){
            const auto& point=paths[edge.path+next];
            nx=point.x;ny=point.y;
        }
    }
    patrol.step(record(),world,mapFrames,nx,ny);
#else
    patrol.step(record(),world,mapFrames);
#endif
    if(ripple
#if TWIN_ROUTE_EVENTS
       &&route_events::advance()
#endif
    ){
#if TWIN_UNLOCKS
        if(reveal.visible()){
            ++reveal.tick;
#if TWIN_AMBIENT
            if(reveal.style==opening::Reveal::Route&&reveal.tick==68)feedback(wii_ambient::MapUnlock);
            if(reveal.style==opening::Reveal::Launch&&reveal.tick==28)feedback(wii_ambient::CannonShot);
#else
            if(reveal.style==opening::Reveal::Route&&reveal.tick==68)feedback(0x01000458);
            if(reveal.style==opening::Reveal::Launch&&reveal.tick==28)feedback(0x0100041c);
#endif
            if(reveal.style==opening::Reveal::WorldClear&&reveal.tick==15)feedback(0x01000464);
            if((p.hit||p.tap)&&!nextRegion)reveal.clear();
            if(ripple==1&&!nextRegion)reveal.clear();
            if(ripple==1&&nextRegion&&reveal.launch())reveal.tick=109;
            camera();
        }
#else
        if(ripple==106)feedback(0x01000458);
#endif
        if(!--ripple&&nextRegion){changeWorld(nextRegion);return;}
        if(nextRegion)return;
    }
    if(enterDelay){if(!--enterDelay)embark();return;}
    if(trip.active){
        #if TWIN_TRANSIT
        const auto window=transit::transfer(trip);
#if TWIN_AMBIENT
        if(window.sound())feedback(wii_ambient::MapPipe);
#else
        if(window.sound())feedback(0x010001b5);
#endif
        const bool travelling=window.active();
#else
        const bool travelling=false;
#endif
        if(int arena=TWIN_EVENTS&&!travelling?patrol.encounter(record(),world,trip):0){
            trace("ambush",world,arena,trip.x,trip.y);
            stage=arena;danger=38;
            feedback(0x0100041d);return;
        }
#if TWIN_MAP_AUDIO
        if(!travelling)map_sound::step();
#elif TWIN_AMBIENT
        if(!travelling&&!trip.rise&&mapFrames%12==0){
            auto* ps=players();
            feedback(ps&&ps->players[0].playerID==1?wii_ambient::MapFootL:wii_ambient::MapFoot);
        }
#endif
        int reached=-1;
        if(trip.advance(reached)){
            focus=reached;
            if(!trip.active)feedback(0x010003fb);
        }
        camera();return;
    }
#if TWIN_GRASSLAND
    if(world==1){
        auto& lens=framing::lens;
        const bool idle=!ripple&&!bag&&!hunt::choice.open;
        if(lens.detached()||(overhead&&idle)){
            const int dx=((p.hold&Right)!=0)-((p.hold&Left)!=0);
            const int dy=((p.hold&Down)!=0)-((p.hold&Up)!=0);
            const bool busy=lens.examine(overhead&&idle,dx,dy,!idle||p.tap||p.hit);
            camera();
            if(busy)return;
        }
    }
#endif
    if(p.hit||p.tap)trace("mapKey",p.hit,p.x,p.y,mapFrames);
    auto& r=record();
    auto& g=land(world);
#if TWIN_GRASSLAND
    if(route_board::touch(p))return;
#endif
#if TWIN_COIN_HUNT
    if(!bag&&hunt::input(p))return;
    if(!bag&&p.tap&&p.y>=205){
        p.hit|=p.x<73?B:p.x<101?L:p.x<167?R:X;
        p.tap=false;
    }
#else
    if(!bag&&p.tap&&p.y>=205&&p.x>=216)p.hit|=X;
#endif
    if(stockInput(p))return;
    if(p.tap){
        if(p.y>=37&&p.y<76&&p.x>=7&&p.x<313){
            changeWorld(1+(p.x-7)/34);return;
        }
        if(p.y>=80&&p.y<200&&p.x>=10&&p.x<310){
            int row=int(p.y>=120)+int(p.y>=160);
            int col=int(p.x>=70)+int(p.x>=130)+int(p.x>=190)+int(p.x>=250);
            int i=1+row*5+col;
#if TWIN_FRIENDS
            if(i==15&&friends::boardGift()){chooseStop(0);return;}
#endif
            if(i<g.count)chooseStop(stop(g,i).id);
            return;
        }
        if(p.y>=205)p.hit|=p.x<91?B:p.x<128?L:p.x<216?R:X;
    }
    if(p.hit&B){quitMap();return;}
    if(p.hit&(L|R)){changeWorld(nextWorld(r,world,(p.hit&R)?1:-1));return;}
    if(p.hit&(A|Start)){chooseStop(focus);return;}
    int dx=((p.hit&Right)!=0)-((p.hit&Left)!=0);
    int dy=((p.hit&Down)!=0)-((p.hit&Up)!=0);
    if(dx||dy){
        int s=nearby(r,world,focus,dx,dy);
        if(s>=0)chooseStop(s);
    }
}
mw_bl(0x002f8380)
void tickMap(void* s){
    if(wii)mapInput();
    reinterpret_cast<void(*)(void*)>(0x1387b0)(s);
}
#if TWIN_TRANSIT && TWIN_ROUTE_EVENTS
#include "Overpass.hpp"
#endif
#include "DrawMap.hpp"
mw_bl(0x0035deb0)
int topCmd(m2d::EmbedLayoutBase_c* l,const char* name,void* acc,unsigned size){
    return reinterpret_cast<int(*)(void*,const char*,void*,unsigned)>(0x47d9d4)(l,name,acc,wii?0x16000:size);
}
mw_bl(0x00360620)
int bottomCmd(m2d::EmbedLayoutBase_c* l,const char* name,void* acc,unsigned size){
    return reinterpret_cast<int(*)(void*,const char*,void*,unsigned)>(0x47d9d4)(l,name,acc,wii?0x23000:size);
}
