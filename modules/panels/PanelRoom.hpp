#pragma once
// Adapter for the native climbable net and the player's own punch input.
struct PanelRoom {
    panels::Board board;
    int cursor,flipping,previous;
    unsigned age,flipTime;
    unsigned char marked[18];
    static int stock(int face) {
        using namespace campaign::satchel;
        static constexpr unsigned char items[]={Mushroom,Mini,Fire,Ice,Penguin,Propeller,Star};
        return unsigned(face)<7?int(items[face]):-1;
    }
    bool start(unsigned key,unsigned sequence) {
        for(auto& grid:grids)if(grid[0]==key){
            *this={};
            const unsigned variant=sequence%6;
            board.faces=cards[grid[1]][variant];
            previous=cursor=flipping=-1;
            campaign::trace("panel start",key,grid[1],variant);
            return true;
        }
        return false;
    }
    int reveal(PlayerObject* p) {
        int face=board.flip(flipping);
        if(face<0)return 0;
        const bool paired=board.count[face]%2==0;
        if(face>=panels::King){
            playSfx(SE_SYS_ROUTE_WRONG,p->position,false);
        }else if(paired){
            playSfx(SE_SYS_MINIGAME_COUNT_UP,p->position,false);
            campaign::awards.add(stock(face));
            for(int j=0;j<18;++j)if(j!=flipping&&board.open(j)&&!marked[j]&&board.faces[j]==face) {
                marked[j]=marked[flipping]=1;
                break;
            }
        }else playSfx(SE_O_Coin_GET,p->position,false);
        campaign::trace("panel flip",flipping,face,board.seen,board.pairs);
        return board.result==panels::Lost?-1:board.result==panels::Sweep?1:0;
    }
    int tick(PlayerObject* p) {
        ++age;
        cursor=p->isStatus(PlayerStatus::cVine)?
            panels::Board::select(p->position.x,-p->position.y-p->height*.5f):-1;
        if(previous!=cursor){
            previous=cursor;
            campaign::trace("panel cursor",cursor,p->position.x,-p->position.y,p->height);
        }
        if(flipTime){
            --flipTime;
            if(flipTime==8)reveal(p);
            if(flipTime==0&&board.result!=panels::Play)return board.result==panels::Sweep?1:-1;
        }else if(p->key.buttonsPressed&PlayerKey::BUTTON_RUN){
            campaign::trace("panel punch",cursor,p->position.x,-p->position.y,p->height);
            if(cursor>=0&&!board.open(cursor)){
                flipping=cursor;flipTime=16;
                playSfx(SE_O_Block_HIT,p->position,false);
            }
        }
        return 0;
    }
    void draw(Canvas& c,float z,unsigned result) const {
        static constexpr float coss[]={0.f,.19509f,.38268f,.55557f,.70711f,.83147f,.92388f,.98079f,1.f};
        for(int i=0;i<18;++i){
            const bool opened=board.open(i),active=i==cursor&&!opened&&!result;
            const bool flippingNow=i==flipping&&flipTime;
            const int f=flippingNow?int(flipTime)-8:8;
            const float squeeze=coss[f<0?-f:f],tilt=coss[8-(f<0?-f:f)]*(f>0?1.f:-1.f);
            const float x=board.cx(i),y=-board.depth(i);
            const float r=active?36:33;
            const float yaw=r*.48f*tilt;
            const int icon=opened?board.faces[i]+1:0;
            const bool hazard=opened&&board.faces[i]>=panels::King;
            const bool good=marked[i]!=0;
            c.color(.24f,.09f,.05f,.8f);
            c.tile(31,x,y-1.7f,z-15,r*squeeze+1,r+1,yaw);
            if(active)c.color(1,1,.91f);
            else if(good)c.color(.28f,.82f,.31f);
            else if(hazard)c.color(.75f,.19f,.17f);
            else c.color(.66f,.32f,.1f);
            c.tile(31,x,y,z-14,r*squeeze,r,yaw);
            c.color();
            c.tile(hazard?11:10,x,y,z-13,(r-2)*squeeze,r-2,yaw*.94f);
            if(opened&&!hazard){
                if(good)c.color(.75f,1,.86f);
                else c.color(1,1,.96f);
                c.tile(31,x,y,z-12.5f,(r-5)*squeeze,r-5,yaw*.84f);
            }
            c.color();
            float a=opened?27:22;
            c.tile(icon,x,y,z-12,(a*squeeze),a,yaw*(a/r));
        }
    }
};
