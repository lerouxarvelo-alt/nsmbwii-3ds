#pragma once
#include "WiiItem.hpp"
#include "Rescue.hpp"

namespace rescue {
using campaign_item::ItemModel;
struct Asset {const char* name;const char* path;unsigned bytes,vertices,start;};
struct Vertex {short x,y,z,nx,ny,nz,joint;};
#include "RescueData.hpp"

static constexpr const Asset* library[]={&RescueOrb,&RescueBox,&RescueTop,&RescueToad,&RescuePrize};
static const Arena* room(){
    unsigned key=campaign::levelKey();
    if((key&255)<33||(key&255)>35)return nullptr;
    for(auto& r:rooms)if(r.key==key)return &r;
    return nullptr;
}
static bool firstRoom(){
    auto* stage=StageInfo::instance();
    return stage&&stage->area==0;
}
static void present(ItemModel& model,const Asset& asset,float x,float y,float z,
                    const short* pose=nullptr,float size=1.f) {
    if(!model.prepare(asset.name,asset.bytes,asset.vertices))return;
    Mtx34 m;
    for(int j=0;j<3;++j){
        for(int k=0;k<4;++k)
            m.rows[j][k]=pose?pose[4*j+k]*(k==3?1.f/256:1.f/4096):(j==k?1.f:0.f);
    }
    m.rows[0][3]+=x;m.rows[1][3]+=y;m.rows[2][3]+=z;
    model.submit(m,size);
}
struct Game {
    State state;
    ItemModel orbs[8],box,lid,toad,rewards[3];
    float z;
    bool queued;
    int side;
    const short (*bones)[12];

    static void load(ResourceMgr* mgr){
        if(room())for(auto* a:library)ItemModel::load(mgr,a->name,a->path);
    }
    static void unload(ResourceMgr* mgr){
        for(auto* a:library)ItemModel::release(mgr,a->name);
    }
    void clear(){
        queued=false;
        for(auto& model:orbs)model.clear();
        for(auto& model:rewards)model.clear();
        box.clear();lid.clear();toad.clear();
        state={};bones=nullptr;side=0;
    }
    void cue(const Point& p,unsigned id){
        playSfx(id,Vec3f(p.x,-float(p.depth),z),false);
    }
    void collect(const Point& pos,int count){
#if TWIN_AMBIENT
        cue(pos,wii_ambient::BalloonBreak);
        if(count==8)cue(pos,wii_ambient::ChestAppear);
#else
        cue(pos,0x010002aa+unsigned(count-1));
#endif
        spawnEffect(BR_Mr_LandSmokeStar_2,Vec3f(pos.x,-float(pos.depth),z));
        campaign::trace("balloon",campaign::levelKey(),count,pos.x,pos.depth);
    }
    void finishEnemies(){
        for(int i=0;i<ice::maxBlocks;i++)sim.finish(game,i,ice::End::Lost);
        sim.clear(game);
        // Ignore decorations, platform supports and unrelated actors. Let
        // Gold detach the enemy hitboxes in its own deferred deletion pass.
        auto* mgr=ActorCollisionCheckMgr::instance();
        if(!mgr)return;
        for(auto* n=mgr->activeList.front();n;n=n->next) {
            if(!n->obj)continue;
            auto* a=n->obj->owner;
            if(!a||!ready(a)||a->layer!=game.layer)continue;
            ice::Kind k;
            if(!ice::classify(a->profileId,k))continue;
            spawnEffect(BR_Mr_LandSmokeStar_2,a->position);
            a->requestDelete();
        }
    }
    void land(const Point& p){
#if TWIN_AMBIENT
        cue(p,wii_ambient::ChestShake);
#else
        cue(p,0x010002d7);
#endif
        spawnEffect(BR_Mr_LandSmokeStar_2,Vec3f(p.x,-float(p.depth),z));
        campaign::trace("chest landed",campaign::levelKey(),p.x,p.depth);
    }
    void release(const Point& p){
#if TWIN_AMBIENT
        cue(p,wii_ambient::ChestOpen);
#else
        cue(p,0x010002d8);
#endif
        campaign::trace("chest open",campaign::levelKey());
    }
    void showReward(const Point& p){
#if TWIN_AMBIENT
        cue(p,wii_ambient::ToadGift);
#else
        cue(p,0x010002d9);
#endif
        campaign::ringComplete=true;
        campaign::trace("rescued",campaign::levelKey(),state.count);
    }
    bool leave(){
        auto* area=BsArea::instance;
        if(!area||area->pauseState!=BsArea::PauseType::NONE)return false;
        campaign::trace("rescue exit",campaign::levelKey());
        area->exitLevel();
        return true;
    }
    bool watching() const {
        return state.open() || state.phase==Phase::Finished;
    }
    void tick(PlayerObject* p,const ice::Box& body,float depth){
        const Arena* r=room();
        if(!r||!firstRoom()||p->isChangeActive)return;
        z=depth;
        bool already=watching();
        state.step(*this,*r,body);
        if(watching()){
            if(!already)side=body.x<r->chest.x?-1:1;
#if TWIN_AMBIENT
            if(state.phase==Phase::Open&&state.age==16)cue(r->chest,wii_ambient::ToadFound);
            if(state.phase==Phase::Award&&state.age==28)
                cue(r->chest,activeRig&&activeRig->isLuigi?wii_ambient::LuigiRescue:wii_ambient::MarioRescue);
#endif
            if(ice::absval(body.x-r->chest.x)>28 || state.age>24||state.phase!=Phase::Open){
                p->speedX=0;p->speed.x=0;
            }
            picker=false;choice=0;shootReady=false;
        }
    }
    void direct(PlayerKey* keys,PlayerObject* p)const{
        keys->buttonsHeld=keys->buttonsPressed=0;
        auto* r=room();
        if(!r||!side||!p||state.phase!=Phase::Open||state.age>26)return;
        float dx=(p->position.x-r->chest.x)*side;
        float x=p->position.x+side*9;
        bool path=game.tile(x,p->position.y-4)!=ice::Tile::Air;
        if(dx<28&&path&&state.age<24)
            keys->buttonsHeld=side<0?PlayerKey::BUTTON_LEFT:PlayerKey::BUTTON_RIGHT;
        else if(state.age==25)keys->buttonsHeld=side<0?PlayerKey::BUTTON_RIGHT:PlayerKey::BUTTON_LEFT;
    }
    void draw(float px,float depth){
        const Arena* r=room();
        if(!r||!firstRoom())return;
        if(state.phase==Phase::Gather){
            int i=0;
            for(unsigned j=0;j<8;++j){
                if(state.gathered(j))continue;
                auto& q=r->spots[j];
                if(ice::absval(px-q.x)>290)continue;
                unsigned f=(state.age+j*13)%(sizeof(bob)/sizeof(*bob));
                present(orbs[i++],RescueOrb,q.x,-float(q.depth),depth+4,bob[f][0],.82f);
            }
            return;
        }
        float x=r->chest.x,y=-float(r->chest.depth)+state.chestHeight();
        if(state.phase==Phase::Finished||ice::absval(px-x)>295)return;
        bool award=state.phase==Phase::Award;
        unsigned f=award?33:state.age>33?33:state.age;
        auto* pose=state.open()?lidOpen[f]:lidShake[state.age%52];
        present(box,RescueBox,x,y,depth+9,pose[0]);
        present(lid,RescueTop,x,y,depth+9,pose[1]);
        if(!state.open())return;
        unsigned t=state.age;
        bones=award&&t<30?toadHop[t]:toadOpen[award?(t>60?120:t+60):t];
        present(toad,RescueToad,x,y+9,depth+8);
        queued=true;
        if(!award)return;
        for(int i=0;i<3;++i){
            int u=int(t)-6*i;
            if(u<1)continue;
            float mix=u<18?u/18.f:1.f;
            float rise=mix*(64+(i==1?7:0))+23*mix*(1-mix);
            present(rewards[i],RescuePrize,x+(i-1)*24*mix,y+10+rise,depth+15,nullptr,mix);
        }
    }
    void commit(){
        if(!queued)return;
        queued=false;
        if(!bones||!toad.object||!toad.valid(RescueToad.bytes,RescueToad.vertices)||
           reinterpret_cast<u32*>(toad.src)[0x9e4/4]!=RescueToad.start-0x9e4)return;
        dynamicgfx::finishDraws();
        float* out=reinterpret_cast<float*>(toad.src+RescueToad.start);
        static_assert(sizeof(bind)/sizeof(*bind)==RescueToad.vertices,"rescue mesh");
        for(auto& vertex:bind){
            auto m=bones[vertex.joint];
            for(int row=0;row<3;++row){
                auto* r=m+row*4;
                out[row]=(r[0]*vertex.x+r[1]*vertex.y+r[2]*vertex.z)*(1.f/4194304)+r[3]*(1.f/256);
                out[3+row]=(r[0]*vertex.nx+r[1]*vertex.ny+r[2]*vertex.nz)*(1.f/4194304);
            }
            out+=9;
        }
    }
};
static Game gameplay;
}
