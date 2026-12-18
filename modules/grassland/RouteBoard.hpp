#pragma once

// Included inside campaign. Board and touch use the very same stop centers.
// Only the schematic coordinates are fixed. Unlocks, branch gates, progress,
// movement direction, collectibles and destination IDs come from Travel.hpp.
namespace route_board {
struct Site { int x,y; };
static Site site(int id){
    switch(id){
        case 0:return {27,70};
        case 1:return {65,70};
        case 2:return {103,70};
        case 3:return {141,70};
        case Tower:return {179,70};
        case 4:return {217,70};
        case 5:return {255,28};
        case 6:return {255,70};
        case Castle:return {293,70};
        case 27:return {103,28};
        case 28:return {141,28};
        case 29:return {217,28};
        case Canon:return {179,116};
        case 46:return {27,28};
        default:return {-100,-100};
    }
}
static int hit(int x,int y){
    int best=2000, result=-1;
    auto& g=land(1);
    for(int i=0;i<g.count;i++){
        int id=stop(g,i).id;
        Site a=site(id);
        int dx=x-a.x,dy=y-a.y;
        // Include the Star Coin strip and ignore decorative whitespace.
        if(dx < -19 ||dx>19||dy< -19||dy>(mainCourse(id)?23:19))continue;
        int distance=dx*dx+dy*dy;
        if(distance<best){best=distance;result=id;}
    }
    return result;
}
static bool canStart(int id){
#if TWIN_HOUSE_EVENTS
    if(village::used(record(),world,id))return false;
#endif
#if TWIN_FRIENDS
    if(id==0)return friends::gift()!=0;
#endif
    return id!=0;
}
static bool touch(Pad& p){
    if(bag||world!=1)return false;
#if TWIN_STOCK && TWIN_COIN_HUNT
    // The modal normally consumes all pad events. Route both X and its
    // matching touch target to stockInput before the challenge receives it.
    if(hunt::choice.open&&((p.hit&X)||(p.tap&&p.x>=216&&p.y>=203))){
        hunt::choice.open=false;
        p.tap=false;p.hit=X;
        return false;
    }
#endif
    if(!p.tap)return false;
#if TWIN_COIN_HUNT
    if(hunt::choice.open){
        if(p.y>=37&&p.y<144){
            p.tap=false;
            if(p.x>=94&&p.x<226&&p.y>=59&&p.y<103)p.hit|=A;
            else return true;
        }else if(p.y>=144&&p.y<203){
            p.tap=false;
            if(p.x>=196)p.hit|=A;
            else return true;
        }
        return false;
    }
#endif
    p.tap=false;
    if(p.y>=203){
#if TWIN_COIN_HUNT
        if(p.x<94)p.hit|=B;
        else if(p.x<216)p.hit|=Y;
#else
        if(p.x<160)p.hit|=B;
#endif
#if TWIN_STOCK
        else p.hit|=X;
#endif
        return false;
    }
    int id=p.y>=141?(p.x<68?0:p.x>=196&&canStart(focus)?int(focus):-1):hit(p.x,p.y);
    if(id>=0){
        errorTimer=0;
        chooseStop(id);
    }
    return true;
}

static void opacity(Panes& p,nw::lyt::Pane* a,int amount){
    if(a&&a->alpha!=amount){p.begin();a->alpha=u8(amount);}
}
static nw::lyt::Pane* line(Panes& p,int i){
    return i<9?p.numbered("WiyWorld",i):p.numbered("WiyLock",i-9);
}
struct Way {
    Site path[4];
    int count=1;
    int length=0;
    void via(Site to){
        Site a=path[count-1];
        length+=absInt(a.x-to.x)+absInt(a.y-to.y);
        path[count++]=to;
    }
    explicit Way(const Link& e){
        path[0]=site(e.from);
        if(e.to==5){via({236,70});via({236,28});}
        if(e.to==Castle&&e.from==5)via({293,28});
        if(e.to==Canon)via({141,116});
        via(site(e.to));
    }
    static Site advance(Site a,Site b,int n){
        return {a.x+(b.x>a.x?n:b.x<a.x?-n:0),a.y+(b.y>a.y?n:b.y<a.y?-n:0)};
    }
    Site point(int dist)const{
        for(int i=1;i<count;i++){
            auto a=path[i-1],b=path[i];
            int len=absInt(b.x-a.x)+absInt(b.y-a.y);
            if(dist<len)return advance(a,b,dist);
            dist-=len;
        }
        return path[count-1];
    }
};
static Site cursor(){
    if(!trip.active)return site(focus);
    int id=trip.legs[trip.cursor];
    auto& e=links[absInt(id)-1];
    Way w(e);
    float part=trip.steps>0?float(trip.frame)/float(trip.steps):0;
    // Project distance along each real walk, including short bend segments.
    // The active leg is reversed when coming back from the far end.
    float traveled=0;
    int distance=0;
    for(int i=0;i<e.len-1;i++){
        int j=id>0?i:e.len-i-2;
        const auto& a=paths[e.path+j];
        const auto& b=paths[e.path+j+1];
        int n=absInt(b.x-a.x)+absInt(b.y-a.y);
        if(i<trip.point)traveled+=n;
        else if(i==trip.point)traveled+=part*n;
        distance+=n;
    }
    int d=distance?int(traveled*w.length/float(distance)+.5f):0;
    return w.point(id>0?d:w.length-d);
}
static void roads(Panes& p,const Record& r){
    int used=0;
    auto& g=land(1);
    for(int i=g.link;i<g.link+g.nlinks;i++){
        auto& e=links[i];
        Way w(e);
        bool active=gateOpen(r,1,e);
        int shown=w.length;
#if TWIN_UNLOCKS
        if(active&&reveal.visible()&&reveal.target(indexOf(g,e.to)))
            shown=bound(reveal.tick-14,0,54)*shown/54;
#endif
        for(int j=1;j<w.count&&used<18;j++){
            auto* rail=line(p,used++);
            auto a=w.path[j-1],b=w.path[j];
            int len=absInt(a.x-b.x)+absInt(a.y-b.y);
            if(shown<=0){p.show(rail,false);continue;}
            if(shown<len)b=Way::advance(a,b,shown);
            shown-=len;
            bool along=a.y==b.y;
            // The short vertical branch to 1-5 passes exactly between
            // the two selection rings. Keep a clear gap on either side.
            int half=(e.to==5&&j>1)?2:3;
            int x=(a.x<b.x?a.x:b.x)-half,y=(a.y<b.y?a.y:b.y)-half;
            int width=absInt(b.x-a.x)+2*half,height=absInt(b.y-a.y)+2*half;
            if(active){
                int u=along?330:337, v=164+(e.gate==Alternate?8:0)+(along?1:2);
                p.blit(rail,x,y,u,v,along?4:6,along?6:4,width,height,512,256);
            }else{
                p.blit(rail,x,y,along?328:321,along?157:156,along?32:6,along?6:32,
                       width,height,512,256);
            }
        }
    }
    while(used<18)p.show(line(p,used++),false);
}
static void badge(Panes& p,nw::lyt::Pane* pane,int id,int x,int y,int size){
    if(id>0&&id<=8){
        p.blit(pane,x-size/2,y-size/2,20*id,0,20,22,size,size);
    }else{
        int d=id==Tower?0:id==Castle?1:id==Canon?5:id==46?11:id==28?9:house(id)?4:7;
        p.blit(pane,x-size/2,y-size/2,20*d,62,20,18,size,size);
    }
}
static void starRow(Panes& p,nw::lyt::Pane* b,int x,int y,int value,int w,int h){
    p.blit(b,x-w/2,y-h/2,32*((value>>2)&7),48,32,12,w,h);
}
struct Caption { int u,v,w,h,alpha; };
static Caption hint(unsigned tick,bool idle,bool surveying){
    // 256 frames per prompt. Fade only the lettering at the switch, so
    // the panel stays steady. Camera mode takes precedence immediately.
    if(surveying)return {400,244,112,12,255};
    int phase=int(tick&255);
    int edge=phase<128?phase:255-phase;
    int alpha=idle&&edge<8?79+22*edge:255;
    if(idle&&(tick&256))return {392,136,120,20,alpha};
    return {300,244,100,12,alpha};
}
static void caption(Panes& p){
#if TWIN_CAMERA
    bool idle=!bag&&!trip.active&&!enterDelay&&!errorTimer;
#if TWIN_UNLOCKS
    idle=idle&&!reveal.visible();
#endif
    auto h=hint(mapFrames,idle,framing::lens.surveying());
#else
    auto h=hint(0,false,false);
#endif
    auto* pane=p.l->getPane("WiyCurrent");
    p.tile(pane,69-h.w/2,117-h.h/2,h.u,h.v,h.w,h.h);
    opacity(p,pane,h.alpha);
}
static void draw(Panes& p){
    auto& g=land(1);
    const auto& r=record();
    auto name=[&](int i){return p.numbered("WiyName",i);};
    caption(p);
    roads(p,r);
    int total;
    int got=tally(r,1,total);
    for(int i=0;i<4;i++){
        int n=i<2?got:total;
        int value=(i&1)?n%10:n/10;
        p.blit(name(i),240+12*i+(i>1?9:0),108,20*value,0,20,22,15,17);
    }
    int selected=trip.active?trip.end:focus;
    int gift=0;
#if TWIN_FRIENDS
    if(friends::boardGift())gift=friends::gift();
    auto* tag=p.l->getPane("WiyGiftTag");
    auto* help=p.l->getPane("WiyHelpTag");
    const Stop* guest=friends::waiting();
    if(!bag&&guest){
        auto a=site(guest->id);
        p.blit(help,a.x+4,a.y-18-int((mapFrames>>4)&1),202,25,22,22,18,18,256,128);
    }else p.show(help,false);
    if(gift&&!bag)p.blit(tag,16,59,1+16*(gift-1),241,14,14,22,22,512,256);
    else p.show(tag,false);
#endif
    for(int i=0;i<14;i++){
        auto* b=p.numbered("WiySlot",i);
        auto* label=p.numbered("WiyLabel",i);
        auto* coins=p.numbered("WiyCoins",i);
        if(i>=g.count){p.show(b,false);p.show(label,false);p.show(coins,false);continue;}
        int id=stop(g,i).id;
        auto a=site(id);
        bool open=unlocked(r,1,id);
        int effect=0;
#if TWIN_UNLOCKS
        if(reveal.visible()&&reveal.target(i)){
            int tick=reveal.tick-68;
            if(tick<0)open=false;
            else if(tick<20)effect=tick*(20-tick)/20;
        }
#endif
        int bits=r.flags[0][id];
        int skin=!open?0:!id?4:(bits&Alternate)?3:(bits&Normal)?2:1;
        int size=32+2*effect;
        p.blit(b,a.x-size/2,a.y-size/2,320+32*skin,0,32,32,size,size,512,256);
        if(id==0&&gift)p.show(label,false);
        else badge(p,label,id,a.x,a.y,20+effect);
        bool visited=false;
#if TWIN_HOUSE_EVENTS
        visited=village::used(r,1,id);
#endif
        // Dim white digits more than the pictograms. The roofs and gates
        // should be readable against the dark sockets even before unlock.
        int lockedInk=(id>0&&id<=8)?202:244;
        opacity(p,label,visited?115:open?255:lockedInk);
        if(mainCourse(id))starRow(p,coins,a.x,a.y+18,bits,27,10);
        else if(id!=27&&id!=28)p.show(coins,false);
    }
    auto a=cursor();
    auto* player=players();
    bool luigi=player&&player->players[0].playerID==1;
    p.tile(p.numbered("WiySlot",14),a.x-22,a.y-22,320+(luigi?44:0),32,44,44);
    auto* icon=p.numbered("WiyLabel",14);

    bool main=mainCourse(selected);
    if(selected>0&&selected<9){
        p.blit(name(4),77,148,0,81,96,16,96,22);
        badge(p,icon,selected,179,159,22);
        p.show(name(5),false);
    }else if(!selected&&gift&&gift!=3){
        p.blit(name(4),91,162,gift==1?0:106,gift==1?98:81,96,16,96,17);
        p.show(icon,false);
        p.show(name(5),false);
    }else{
        // Native-sized headers are packed in the right margin of TwinBoard.
        int t=selected==Canon?1:selected==46?2:selected==27?3:selected==29?4:
            selected==28?5:selected==Castle?6:selected==Tower?7:gift==3?5:0;
        p.show(name(4),false);
        if(!main)badge(p,icon,selected?selected:gift==3?28:0,84,171,23);
        else p.show(icon,false);
        int w=t<3?64:t==7?72:96;
        int u=t<3?320+64*t:320+96*((t-3)%2);
        int v=t<3?76:96+20*((t-3)/2);
        p.tile(name(5),(main?136:149)-w/2,main?149:161,u,v,w,20);
    }
    // Houses have no Star Coin row. Borrow the two unused rows to keep
    // the selected course's three coins at full resolution.
    for(int i=0;i<3;i++){
        auto* coin=p.numbered("WiyCoins",i==2?14:indexOf(g,27+i));
        if(!main){p.show(coin,false);continue;}
        bool found=r.flags[0][selected]&(4<<i);
        p.blit(coin,97+27*i,171,found?226:200,found?24:0,24,24);
    }
    if(canStart(selected)){
        p.tile(name(6),201,153+(enterDelay?2:0),410,34,102,40);
        opacity(p,name(6),trip.active?130:255);
#if TWIN_HOUSE_EVENTS
    }else if(village::used(r,1,selected)){
        p.tile(name(6),234,155,480,0,32,32);
        opacity(p,name(6),255);
#endif
    }else p.show(name(6),false);
}
#if TWIN_COIN_HUNT
// Challenge mode uses the same cream panel and Play target. All scoring,
// choice handling and save records still belong to the Coin Hunt module.
static void challenge(Panes& p){
    auto& r=record();
    auto label=[&](int i){return p.numbered("WiyLabel",i);};
    auto name=[&](int i){return p.numbered("WiyName",i);};
    // Hide the route markers. Reuse nine idle path panes to preserve
    // the native-size title card corners over the landscape.
    p.show("WiyCurrent",false);
    for(int i=9;i<18;i++)p.show(line(p,i),false);
    static constexpr int xs[]={8,15,305,312},ys[]={6,14,125,133};
    static constexpr int us[]={344,351,353,360},vs[]={164,172,180,188};
    for(int row=0;row<3;row++)for(int col=0;col<3;col++){
        p.blit(line(p,3*row+col),xs[col],ys[row],us[col],vs[row],
            us[col+1]-us[col],vs[row+1]-vs[row],
            xs[col+1]-xs[col],ys[row+1]-ys[row],512,256);
    }
    static_assert(hunt::stages==1,"Grassland presents the World 1 challenge only");
    for(int i=0;i<15;i++){
        opacity(p,label(i),255);
        p.show(p.numbered("WiySlot",i),false);
        if(i>4)p.show(p.numbered("WiyCoins",i),false);
        if(i>9)p.show(label(i),false);
    }
    p.blit(label(0),54,29,100,99,84,15,117,21);
    p.blit(label(1),178,27,226,24,24,24);
    p.blit(label(2),202,28,20*hunt::picked(r),0,20,22);
    p.blit(label(3),218,27,240,99,16,15,14,22);
    p.blit(label(4),232,28,20*(hunt::stages*3),0,20,22);
    for(int i=0;i<3;i++){
        bool found=r.flags[0][hunt::file]&(4<<i);
        p.blit(label(5+i),104+40*i,61,found?226:200,found?24:0,24,24,32,32);
    }
    p.blit(label(8),75,104,100,114,150,14,170,16);
    p.blit(label(9),108,148,184,99,56,15,56,15);
    for(int i=0,v=r.best[0][hunt::file];i<5;i++,v/=10)
        p.blit(p.numbered("WiyCoins",i),160-i*16,170,20*(v%10),0,20,22,19,22);
    for(int i=0;i<6;i++)p.show(name(i),false);
    p.tile(name(6),201,153,410,34,102,40);
    opacity(p,name(6),255);
#if TWIN_FRIENDS
    p.show("WiyHelpTag",false);
    p.show("WiyGiftTag",false);
#endif
}
#endif
}
