#pragma once
// Coordinates are those of the native bonus room. This adapter controls
// the actual player only while the cannon is carrying or firing them.
using campaign_item::ItemModel;
struct BlastRoom {
    blast::Flight flight;
    ItemModel balloons[14],pedestal[4],barrel[4],badge;
    unsigned held,pressed;
    int waiting;
    static void fetch(ResourceMgr* m){
        if((campaign::levelKey()&255)==26)
            for(auto& a:library)ItemModel::load(m,a.name,a.path);
    }
    static void unload(ResourceMgr* m){
        for(auto& a:library)ItemModel::release(m,a.name);
    }
    void clear(){
        for(auto& a:balloons)a.clear();
        for(auto& a:pedestal)a.clear();
        for(auto& a:barrel)a.clear();
        badge.clear();
    }
    bool start(unsigned key){
        unsigned w=key>>8;
        if((key&255)!=26||w<1||w>9)return false;
        flight.start({points,routes,orbs,&rooms[w-1],aim});
        waiting=-1;
        campaign::trace("blast room",key,flight.data.room->count);
        return true;
    }
    bool direct(PlayerKey* keys,PlayerObject* p){
        using K=PlayerKey;
        if(!p||!keys)return false;
        held=keys->buttonsHeld;
        pressed=keys->buttonsPressed;
        if(flight.phase==blast::Walk){
            if(flight.nearby(p->position.x,-p->position.y)<0||
               !(pressed&(K::BUTTON_DOWN|K::BUTTON_JUMP)))return false;
        }
        // Do not send a second jump or a power-up move to Gold when the
        // launch key was pressed. Normal controls resume at the map.
        keys->buttonsPressed=keys->buttonsHeld=0;
        if(flight.phase==blast::Aim&&flight.age>=3&&(pressed&K::BUTTON_JUMP))
            keys->buttonsPressed=keys->buttonsHeld=K::BUTTON_JUMP;
        return true;
    }
    static void cue(PlayerObject* p,int sound){playSfx(sound,p->position,false);}
    int tick(PlayerObject* p){
        using K=PlayerKey;
        const unsigned edge=pressed;
        pressed=0;
        auto& f=flight;
        if(f.phase==blast::Walk){
            waiting=f.nearby(p->position.x,-p->position.y);
            if(waiting>=0&&(edge&(K::BUTTON_DOWN|K::BUTTON_JUMP))){
                f.board(waiting,p->position.x,-p->position.y-p->height*.5f);
                campaign::trace("blast load",waiting,p->position.x,-p->position.y);
#if TWIN_AMBIENT
                cue(p,wii_ambient::CannonAppear);
#else
                cue(p,SE_O_CannonWarp_TURN_END);
#endif
            }
        }
        const auto last=f.phase;
        int turn=bool(held&K::BUTTON_RIGHT)-int(bool(held&K::BUTTON_LEFT));
        if(held&K::BUTTON_UP)turn=f.wheel<0?1:f.wheel>0?-1:0;
        int prev=f.wheel;
        unsigned gain=f.step(turn,(edge&K::BUTTON_JUMP)!=0);
        if(f.phase==blast::Walk)return 0;
        if(f.phase==blast::Aim&&prev!=f.wheel&&f.age%9==0)cue(p,0x010003f8);
        if(f.phase==blast::Fire&&last!=blast::Fire){
            campaign::trace("blast shot",f.selected,f.wheel);
#if TWIN_AMBIENT
            cue(p,wii_ambient::CannonShot);
#else
            cue(p,SE_O_CannonWarp_SHOOT);
#endif
        }
        if(gain){
#if TWIN_AMBIENT
            cue(p,wii_ambient::BalloonBreak);
#else
            cue(p,SE_O_Item_BALLOON_BRAKE);
#endif
            campaign::trace("blast hit",gain,f.score,f.hitCount);
        }
        float y=-f.player.y-p->height*.5f;
        if(y<-432)y=-432;
        if(y>-257)y=-257;
        p->position.x=f.player.x;p->position.y=y;
        p->speedX=p->speed.x=0;
        p->speed.y=(f.phase==blast::Fire)?1.f:0;
        p->posDelta.x=p->posDelta.y=0;
        if(!f.done)return 0;
        campaign::awards.lives=u8(f.score);
        if(f.score)cue(p,SE_SYS_1UP);
        return f.score?1:-1;
    }
    void rails(Canvas& c,float z)const{
        auto& room=*flight.data.room;
        const sead::Color4f rim(.19f,.13f,.08f,.95f),gold(1.f,.82f,.37f,1.f);
        for(unsigned j=0;j<room.routes;++j){
            auto& r=routes[room.route+j];
            unsigned edges=r.count==2?1:r.count;
            for(unsigned k=0;k<edges;++k){
                auto& a=points[r.first+k];auto& b=points[r.first+((k+1==r.count)?0:k+1)];
                c.line(a.x/16.f,-a.y/16.f,b.x/16.f,-b.y/16.f,z-24,2.3f,rim);
                c.line(a.x/16.f,-a.y/16.f,b.x/16.f,-b.y/16.f,z-23,.95f,gold);
            }
        }
    }
    void draw(Canvas& c,float z,unsigned ending)const{
        const auto& f=flight;
        rails(c,z);
        for(unsigned j=0;j<f.data.room->count;++j){
            auto& b=f.targets[j];
            if(!b.popped||b.popped>36)continue;
            float s=12+float(36-b.popped)*.18f;
            c.color(1,1,1,(36.f-b.popped)/36);
            c.tile(12+orbs[f.data.room->first+j].value,b.center.x,-b.center.y+.6f*b.popped,z+16,s,s);
        }
        if(f.phase==blast::Walk){
            for(int j=0;j<4;++j){
                bool ready=waiting==j;
                c.color(1,1,1,ready?1.f:.8f);
                c.tile(18,f.cannon(j),-393,z+16,ready?17:12,ready?17:12);
            }
        }
        if(f.phase==blast::Aim){
            auto u=f.direction();
            for(int i=0;i<7;++i){
                float d=22+8*i+(f.elapsed%16)*.5f;
                float r=3.25f-i*.17f;
                c.color(.6f,.12f,.08f,1);
                c.tile(19,f.cannon(f.selected)+u.x*d,-f.axis-u.y*d,z+21,r+1,r+1);
                c.color(1,.99f,.77f,1);
                c.tile(19,f.cannon(f.selected)+u.x*d,-f.axis-u.y*d,z+22,r,r);
            }
        }
        if(ending&&f.score){
            unsigned n=f.score;
            c.color(1,1,1);
            if(f.data.room==rooms){
                // Seven single-life targets in W1. Keep the tally below the
                // rails, and clear of even a tall player landing mid-room.
                const float span=n*9.f+15.f;
                float mid=720.f;
                if(f.player.x>mid-span&&f.player.x<mid+span)
                    mid=f.player.x+(f.player.x<mid?span:-span);
                for(unsigned j=0;j<n;++j){
                    const float x=mid+(float(j)-(n-1)*.5f)*18.f;
                    c.tile(20,x,-398.f,z+22,17,17);
                }
            }else{
                for(unsigned j=0;j<n;++j)
                    c.tile(19,720+(float(j)-(n-1)*.5f)*6,-404,z+22,4,4);
            }
        }
    }
    static void show(ItemModel& obj,int i,Mtx34& m,float scale){
        auto& a=library[i];
        if(obj.prepare(a.name,a.bytes,a.vertices))obj.submit(m,scale);
    }
    static Mtx34 base(float x,float y,float z) {
        Mtx34 m;
        for(int i=0;i<3;++i)for(int j=0;j<4;++j)m.rows[i][j]=(i==j?(i==1?1.f:-1.f):0.f);
        m.rows[0][3]=x;m.rows[1][3]=y;m.rows[2][3]=z;
        return m;
    }
    void models(float z){
        auto& f=flight;
        for(unsigned j=0;j<f.data.room->count;++j){
            auto& target=f.targets[j];
            if(target.popped)continue;
            auto* pose=sway[(f.elapsed+j*5)%(sizeof(sway)/sizeof(sway[0]))];
            Mtx34 m;
            for(int r=0;r<3;++r){
                for(int k=0;k<3;++k)m.rows[r][k]=pose[4*r+k]*(1.f/4096);
                m.rows[r][3]=pose[4*r+3]*(.36f/256);
            }
            m.rows[0][3]+=target.center.x;m.rows[1][3]-=target.center.y;
            m.rows[2][3]+=z-9;
            show(balloons[j],orbs[f.data.room->first+j].value-1,m,.36f);
        }
        constexpr float size=.45f;
        for(int j=0;j<4;++j){
            float x=f.cannon(j);
            bool selected=j==f.selected;
            float depth=z+(selected?15.f:-7.f);
            // Only the loaded tube should cover Mario. The badge sits
            // 14.4 units ahead of the pivot, even after a vertical shot.
            const bool loaded=selected&&(f.phase==blast::Enter||f.phase==blast::Aim||f.phase==blast::Fire);
            if(f.data.room==rooms&&!loaded)depth=z-32.f;
            auto a=base(x,-f.floor,depth);
            show(pedestal[j],4,a,size);
            auto b=a;
            auto aimVec=selected?f.direction():blast::Vec{0.f,-1.f};
            float s=aimVec.x,co=-aimVec.y;
            unsigned frame=selected&&f.phase==blast::Fire&&f.age<32?f.age:31;
            auto* r=recoil[frame];
            b.rows[0][0]=-co*r[0]/4096;b.rows[1][0]=s*r[0]/4096;
            b.rows[0][1]=s*r[5]/4096;b.rows[1][1]=co*r[5]/4096;
            b.rows[1][3]+=r[7]*(size/256);
            show(barrel[j],5,b,size);
            if(selected){
                auto m=base(x,-f.axis,depth+32*size);
                show(badge,6,m,size);
            }
        }
    }
};
