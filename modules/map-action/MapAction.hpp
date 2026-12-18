#pragma once
// The map drives the timeline. Skipping a reveal, reloading, or moving off
// a region needs no separate reset. Drawing never advances a patrol.
namespace map_action {
namespace data=encounters::action_data;

static int scaled(int v,int percent) {
    return (v*percent+(v<0?-50:50))/100;
}

static void sprite(Panes& p,nw::lyt::Pane* pane,const data::Cell& cell,
                   int x,int y,int sx=100,int sy=100,bool left=false,bool shared=false) {
    int width=scaled(cell.w,sx),height=scaled(cell.h,sy);
    x+=scaled(left?-cell.dx-cell.w:cell.dx,sx);
    y+=scaled(cell.dy,sy);
    if(width<1||height<1||x>=400||y>=240||x+width<=0||y+height<=0){
        p.show(pane,false);return;
    }
#if TWIN_MAP_ACTION_DETAIL
    // The pole pane doubles as the opening door strip. Leave that pane
    // on TwinWalk. The separate cloth pane uses the bottom of the page.
    if(shared && &cell!=&data::flags[10]&&actor_detail::bind(p,pane)){
        p.blit(pane,x,y,cell.u-128,cell.v-416+96,cell.w,cell.h,width,height,128,128);
        return;
    }
#endif
    p.blit(pane,x,y,left?cell.u+cell.w:cell.u,cell.v,left?-cell.w:cell.w,cell.h,
           width,height,shared?256:128,shared?512:128);
}

static int entering(int id) {
#if TWIN_GRASSLAND
    if(world==1&&(id==Tower||id==Castle))return stage==id?grassland::entryTick():-1;
#endif
    return enterDelay&&stage==id ? bound(18-int(enterDelay),0,18) : -1;
}

static int victory(int id) {
    return reveal.visible()&&reveal.origin==id ? reveal.tick : -1;
}

static int stretch(int index,int t,int& dx) {
    dx=0;
    const int type=index%2;
    const auto& box=data::buildings[index];
    if(!box.w||t<0||t>=(type?51:17))return 0;
    const auto& scale=(type?data::castle:data::tower)[t];
    dx=(box.w*(scale.x-1000)+(scale.x<1000?-1000:1000))/2000;
    return ((box.h-box.base)*(scale.y-1000)+(scale.y<1000?-500:500))/1000;
}

#if TWIN_LANDSCAPES
static nw::lyt::TexMap* material(nw::lyt::Pane* pane) {
    auto* m=pane?static_cast<nw::lyt::Picture*>(pane)->material:nullptr;
    return m?static_cast<nw::lyt::TexMap*>(m->mem):nullptr;
}

static bool share(Panes& p,nw::lyt::Pane* pane,int j) {
    // The layout allocates distinct TexMap instances per pane, even for
    // repeated material names. Borrow the already installed page only.
    auto* src=material(p.numbered("WiyLocal",j));
    auto* dst=material(pane);
    auto& page=landscape::pages;
    if(!src||!dst||src->u32Format!=page.format()||dst->u32Format!=page.format()||
       src->width!=page.x||src->height!=page.y||!src->physicalAddress)return false;
    if(dst->physicalAddress!=src->physicalAddress){
        p.begin();
        dst->physicalAddress=src->physicalAddress;
        dst->width=dst->realWidth=src->width;
        dst->height=dst->realHeight=src->height;
        dst->u32WidthHeight=src->u32WidthHeight;
    }
    return true;
}
static int span(int offset,int length,int dest) {
    return int(float(offset)*float(dest)/float(length)+.5f);
}
static void detail(Panes& p,nw::lyt::Pane* pane,int j,const data::Building& box,int dx,int dy) {
    // Reuse the page already installed by landscape::show. The W2 and W3
    // towers straddle a texture boundary. Adjacent panes must round the
    // shared destination edge to the exact same coordinate.
    const auto& page=landscape::pages;
    if(!landscape::pixels||page.id!=unsigned(world)||unsigned(j)>=page.count){
        p.show(pane,false);return;
    }
    int sx=j&&page.w>page.x?int(page.x):0;
    int sy=j&&page.h>page.y?int(page.y):0;
    int u=2*box.x-sx,v=2*box.y-sy;
    int l=bound(-u,0,2*box.w),top=bound(-v,0,2*box.h);
    int r=bound(int(page.x)-u,0,2*box.w),bottom=bound(int(page.y)-v,0,2*box.h);
    if(l>=r||top>=bottom||!share(p,pane,j)){p.show(pane,false);return;}
    int x=box.x-viewX-dx,y=box.y-viewY-dy;
    int x0=x+span(l,2*box.w,box.w+2*dx),x1=x+span(r,2*box.w,box.w+2*dx);
    int y0=y+span(top,2*box.h,box.h+dy),y1=y+span(bottom,2*box.h,box.h+dy);
    p.blit(pane,x0,y0,u+l,v+top,r-l,bottom-top,x1-x0,y1-y0,page.x,page.y);
}
#endif

static int lift(int k){
#if TWIN_GRASSLAND
    if(k==0)return route_events::towerLift;
    if(k==1)return route_events::castleLift;
#endif
    return 0;
}
static void landmark(Panes& p) {
    const int id=reveal.origin;
    const int k=(world-1)*2+int(id==Castle);
    int dx=0,dy=0;
    if(world<=8&&(id==Tower||id==Castle)&&reveal.visible())
        dy=stretch(k,reveal.tick,dx);
    for(int j=0;j<2;++j){
        auto* pane=p.numbered("WiyDoor",j);
        if(!dx&&!dy){p.show(pane,false);continue;}
        auto box=data::buildings[k];
        box.y-=lift(k);
        int x=box.x-viewX-dx,y=box.y-viewY-dy;
        if(x>=400||y>=240||x+box.w+2*dx<=0||y+box.h+dy<=0){p.show(pane,false);continue;}
#if TWIN_LANDSCAPES
        detail(p,pane,j,box,dx,dy);
#else
        if(j)p.show(pane,false);
        else p.blit(pane,x,y,box.x,box.y,box.w,box.h,box.w+2*dx,box.h+dy,box.tw,box.th);
#endif
    }
}

#if TWIN_GRASSLAND
// Reproject the moving door using the very same scale and pivot as the
// fortress shake. Do not move the surrounding arch or duplicate its steps.
static bool portal(Panes& p,int i,int onset,int exitTick,int dx,int dy){
    namespace gates=route_events::gates;
    auto* pane=p.numbered("WiyPortal",i);
    if(onset<0&&exitTick<0){p.show(pane,false);return false;}
    unsigned phase=onset>=0?gates::enter[i][onset]:gates::leave[i][exitTick];
    if(!phase){p.show(pane,false);return true;}
    if(!actor_detail::portals.bind(p,pane)){
        p.show(pane,false);return false;
    }
    auto box=data::buildings[i];
    box.y-=lift(i);
    const auto& f=gates::panels[i*gates::count+phase-1];
    int x0=box.x-dx-viewX+span(f.x-box.x,box.w,box.w+2*dx);
    int x1=box.x-dx-viewX+span(f.x+f.w-box.x,box.w,box.w+2*dx);
    int y0=box.y-dy-viewY+span(f.y-box.y,box.h,box.h+dy);
    int y1=box.y-dy-viewY+span(f.y+f.h-box.y,box.h,box.h+dy);
    p.blit(pane,x0,y0,f.u,f.v,f.du,f.dv,x1-x0,y1-y0,256,256);
    return true;
}
#endif

static void structure(Panes& p,int i,bool cleared) {
    const int id=i?Castle:Tower;
    const int k=(world-1)*2+i;
    auto pole=encounters::banners[k];
    if(pole.x>=0)pole.y-=lift(k);
    auto* rod=p.numbered("WiyRaise",i);
    auto* banner=p.numbered("WiyBanner",i);
    if(world>8||pole.x<0){
        p.show(rod,false);p.show(banner,false);return;
    }
    const int onset=entering(id);
    const int t=cleared?victory(id):-1;
    const auto& box=data::buildings[k];
    int dx=0,offset=stretch(k,t,dx);

    // The door strip shares its pane with the pole. During a replay
    // entry, use the one-piece flag so it stays planted on the roof.
    const int delay=i?24:12;
    bool swinging=box.w&&(onset>=0||(t>=0&&t<delay));
#if TWIN_GRASSLAND
    if(world==1&&portal(p,i,onset,t>=0&&t<delay?(i?t*27/24:t*27/12):-1,dx,offset))swinging=false;
#endif
    if(swinging){
        const auto& door=encounters::places[(world-1)*3+i];
        const int pose=onset>=0?data::opening[onset]:data::closing[i?t*27/24:t*27/12];
        int shift=((i?2:3)*door.width+13)/26;
#if TWIN_GRASSLAND
        if(world==1)shift=-6;
#endif
        if(pose)map_motion::frame(p,rod,door,(i?1:113)+28*(pose-1),497,26,14,0,shift-offset/5-lift(k));
        else p.show(rod,false);
        if(cleared&&t<0)sprite(p,banner,data::flags[11],pole.x-viewX,pole.y-viewY,100,100,false,true);
        else p.show(banner,false);
        return;
    }
    if(!cleared||(t>=0&&t<delay)){
        p.show(rod,false);p.show(banner,false);return;
    }
    const int frame=t<0?30:bound(t-delay,0,30);
    const auto& growth=data::growth[frame];
    int x=pole.x-viewX,y=pole.y-viewY-offset+growth.offset;
    const int size=world==4?98:world==8?132:119;
    const int h=scaled(size,growth.height);
    sprite(p,rod,data::flags[10],x,y,size,h,false,true);
    // Three source frames per sample. Offset neighbouring masts slightly.
    const unsigned wind=(mapFrames+11*i+world*3)/3;
    sprite(p,banner,data::flags[wind%10],x,y,scaled(size,growth.width),h,false,true);
}

static void finalGate(Panes& p,nw::lyt::Pane* pane) {
    int t=entering(Castle);
    const int away=victory(Castle);
    if(t<0&&away>=0&&away<24)t=away<6?3*away:24-away;
    if(t<3){p.show(pane,false);return;}
    const int pose=t<7?0:t<11?1:t<15?2:3;
    const auto& box=data::bars[pose];
    const auto& root=data::gate[0];
    p.blit(pane,root.x-viewX+box.dx,root.y-viewY+box.dy,box.u,box.v,box.w,box.h,
           32,25,128,128);
}

static void patrols(Panes& p,int x,int y) {
#if TWIN_MAP_ACTION_DETAIL && TWIN_FRIENDS
    if(world==1)actor_detail::bind(p,p.l->getPane("WiyKidnap"));
#endif
#if TWIN_GRASSLAND
    auto* waiting=world==1?p.l->getPane("WiyLookout"):nullptr;
    if(waiting)p.show(waiting,false);
#endif
    bool contact=danger!=0;
    const int returned=world<=8&&encounters::arena(stage)&&ripple&&
        record().events[encounters::index(world)]?110-int(ripple):-1;
    for(int i=0;i<4;++i){
        auto* pane=p.numbered("WiyPrize",i);
#if TWIN_MAP_ACTION_DETAIL
        actor_detail::bind(p,pane);
#endif
        if(world==1&&i){
            auto& tip=data::tips[i-1];
            const int size=i==1?100:77;
            sprite(p,pane,data::pennants[(mapFrames/5+i*3)%4],
                   tip.x-viewX,tip.y-viewY,size,size);
            continue;
        }
        if(world==8&&i==3){finalGate(p,pane);continue;}
        if(world>8){p.show(pane,false);continue;}
        const auto* poses=data::poses+(world-1)*14;
        if(i==0&&returned>=0&&returned<48){
            // A defeated patrol already left the simulation. This short
            // recoil uses the return stop and never restores its hitbox.
            int t=returned;
            int lift=t*(44-t)/13;
            int size=t<24?116:bound((48-t)*5,0,116);
            int pose=t<5?11:t<15?12:13;
            if(world==1){lift=0;size=t<25?110:bound((48-t)*5,0,110);}
            if(world==2){lift=0;size=bound(130-t*3,0,120);}
#if TWIN_GRASSLAND
            if(world==1)size=scaled(size,72);
#endif
            sprite(p,pane,poses[pose],x+18+t/2,y-lift,size,size);
            continue;
        }
        const auto& actor=patrol.people[i];
        if(!actor.visible){p.show(pane,false);continue;}
        int px=actor.x-viewX,py=actor.y-viewY;
        int pose=actor.cell;
        bool left=actor.left;
        int sx=100,sy=100;
        if(contact&&actor.hit(trip.x,trip.y,trip.rise)){
            contact=false;
            const int t=bound(38-int(danger),0,38);
            const int side=actor.x==trip.x?(left?1:-1):actor.x>trip.x?1:-1;
            left=side>0;
            const int action=t<6?0:t<13?1:t<19?2:3;
            pose=8+action;
            int force=bound(t,0,9);
            int pull=t<12?0:bound(21-absInt(t-25)*2,0,16);
            if(world==2){
                sx=sy=100+force*5;
                py+=force;
            }else{
                int goal=x+side*(25-pull);
                px+=(goal-px)*force/9;
                int apex=bound(t-5,0,28);
                py-=apex*(28-apex)/11;
                sx=100+force*3+(t<6?8:0);
                sy=100+force*3-(t<6?12:0);
                if(world==5)sy+=18;
            }
        }else if(world==2){
            // The authored trap begins and ends below ground.
            const int age=mapFrames%140;
            if(age<12)pose=8+age/3;
            if(age>=110)pose=age<115?12:13;
            sx=sy=bound(age*14,8,100);
        }
#if TWIN_GRASSLAND
        if(world==1&&waiting){
            if(pose<8){
                const int cell=patrol.watch.frame(mapFrames);
                const int u=32*(cell%8),v=32*(cell/8);
                p.show(pane,false);
                p.blit(waiting,px-12,py-19,left?u+32:u,v,left?-32:32,32,24,22,256,128);
                continue;
            }
            sx=scaled(sx,77);sy=scaled(sy,70);
        }
#endif
        sprite(p,pane,poses[pose],px,py,sx,sy,left);
    }
}
}
