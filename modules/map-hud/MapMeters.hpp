#pragma once
// UV indices match gold_marks.py. All positions are in the native top
// screen coordinate system, independent of the world camera.
namespace meters {
static void glyph(Panes& p,nw::lyt::Pane* pane,int i,int cx,int cy,int w=25,int h=25){
#if TWIN_GRASSLAND
    if(world==1&&(i==12||i==15)){
        p.blit(pane,cx-w/2,cy-h/2,240,i==12?64:84,16,16,w,h,256,128);
        return;
    }
#endif
    p.blit(pane,cx-w/2,cy-h/2,32*(i&7),32*(i>>3),32,32,w,h,256,128);
}
static int emblem(int s){
    s=courseOf(s);
    if(s>0&&s<=8)return s;
    if(s==Tower)return 16;
    if(s==Castle)return world==8?19:17;
    if(s==Ship)return 19;
    if(s==Ghost)return 18;
    if(s==Canon)return 23;
    if(s==26)return 21;
    if(s==28||(s==29&&(world==4||world==7)))return 22;
    if(house(s))return 20;
    return !s?14:25;
}
static void road(Panes& p,nw::lyt::Pane* pane,int x,int y,int color,int z){
    int w=(z*9+4)/10,h=(w*5+4)/9;
    if(color==3){
        glyph(p,pane,14,x,y,20,15);
    }else{
        glyph(p,pane,28+(color==4?3:color),x,y,w,h);
    }
}
#if TWIN_GRASSLAND
// The three original W, world number and dash panes now hold the W1
// plate, lives backing and raised lettering. All four use LeafMarks.
static void coursePlate(Panes& p,int id,bool arriving,bool wide){
    p.blit(p.numbered("WiyLevel",0),10,13,160,64,80,36,80,36,256,128);
    auto* base=p.numbered("WiyLevel",1);
    if(arriving)p.show(base,false);
    else p.blit(base,10,50,96,64,60,28,wide?72:60,28,256,128);
    p.blit(p.numbered("WiyLevel",2),18,1,96,96,64,32,64,32,256,128);
    auto* mark=p.numbered("WiyLevel",3);
#if TWIN_HINT_THEATER
    auto* peach=p.l->getPane("WiyPeachIcon");
    if(id==46){
        p.show(mark,false);
        p.blit(peach,55,21,0,0,32,32,24,24,32,32);
        return;
    }
    p.show(peach,false);
#endif
    if(id>=1&&id<=6){
        p.blit(mark,59,21,160+(id-1)*16,104,16,24,16,24,256,128);
        return;
    }
    int i=emblem(id);
#if TWIN_FRIENDS
    if(!id&&!arriving){
        int gift=friends::gift();
        if(gift)i=19+gift;
    }
#endif
    // Red, green and star houses and the cannon move to W1's free cells.
    i=i==20?10:i==21?11:i==22?13:i==23?18:i==25?14:i;
    glyph(p,mark,i,67,33,25,25);
}
#endif
static void hideMeters(Panes& p){
    for(int i=0;i<3;++i)p.show(p.numbered("WiyLevel",4+i),false);
    for(int i=0;i<4;++i)p.show(p.numbered("WiyLives",i),false);
    for(int i=0;i<5;++i)p.show(p.numbered("WiyTotal",i),false);
    p.show("WiyFace",false);p.show("WiyButton",false);
}
#if TWIN_GRASSLAND
// Called immediately after draw. Returning to normal play needs no reset:
// draw has already restored all four of the reused level panes this frame.
static void survey(Panes& p,bool active,unsigned frame){
    if(!active)return;
    hideMeters(p);
#if TWIN_HINT_THEATER
    p.show("WiyPeachIcon",false);
#endif
    // corseSelectUIGuide_37_loopArrow: zero-tangent keys at 0, 15, 30.
    // The source moves each arrow outward 4 px, or 2 on the top screen.
    int t=frame%30;
    if(t>15)t=30-t;
    const int d=(2*t*t*(45-2*t)+1687)/3375;
    p.blit(p.numbered("WiyLevel",0),20-d,102,152,32,-24,32,23,36,256,128);
    p.blit(p.numbered("WiyLevel",1),357+d,102,128,32,24,32,23,36,256,128);
    p.blit(p.numbered("WiyLevel",2),183,20-d,256,32,-32,24,33,25,256,128);
    p.blit(p.numbered("WiyLevel",3),183,195+d,256,56,-32,-24,33,25,256,128);
}
#endif
static void draw(Panes& p,bool free){
    auto& r=record();
    auto* ps=players();
    unsigned lives=ps?ps->players[0].lifeCount:r.lives;
    const int lvl=courseOf(focus);
#if TWIN_MAP_ARRIVAL
    const bool arriving=arrival::state.live;
    const int title=arriving?arrival::state.title():focus;
#else
    const bool arriving=false;
    const int title=focus;
#endif
#if TWIN_GRASSLAND
    const bool plate=world==1;
    if(plate)coursePlate(p,title,arriving,lives>=100);
    else
#else
    const bool plate=false;
#endif
    {
        auto top=[&](int i,int image,int x,int w=25){glyph(p,p.numbered("WiyLevel",i),image,x,17,w,w);};
        top(0,10,19,27);
        top(1,world,39,27);
        top(2,11,54);
#if TWIN_HINT_THEATER
        bool theater=world==1&&title==46;
        if(world==1){
            auto* icon=p.l->getPane("WiyPeachIcon");
            if(theater){
                p.show(p.numbered("WiyLevel",3),false);
                p.blit(icon,58,3,0,0,32,32,27,27,32,32);
            }else p.show(icon,false);
        }
        if(!theater)
#endif
        top(3,emblem(title),71,!arriving&&title>0&&title<9?27:26);
    }
    if(arriving){
        hideMeters(p);
        return;
    }
    if(plate){
        p.move(p.l->getPane("WiyFace"),14,54,20,20);
        glyph(p,p.numbered("WiyLives",3),12,36,65,17,17);
    }else{
        p.move(p.l->getPane("WiyFace"),309,6,22,22);
        glyph(p,p.numbered("WiyLives",3),12,338,18,23,23);
    }
    const bool pair=plate&&lives<100;
    for(int i=0;i<3;++i){
        unsigned q=i==0?100:i==1?10:1;
        int value=lives>=q*10?15:int(lives/q);
        auto* digit=p.numbered("WiyLives",i);
        if(pair&&!i)p.show(digit,false);
        else if(plate)glyph(p,digit,value,48+12*(i-int(pair)),64,18,18);
        else glyph(p,digit,value,354+i*16,17,25,26);
        lives%=10*q;
        if(value!=15)lives%=q;
        auto* coin=p.numbered("WiyLevel",4+i);
        int lift=0;
        bool found=lvl<48&&(r.flags[world-1][lvl]&(4<<i));
#if TWIN_MILESTONES
        if(found)lift=milestones::report.lift(i,mapFrames);
#endif
        if(!mainCourse(lvl))p.show(coin,false);
        else if(plate)glyph(p,coin,found?26:25,100+i*19,39-lift,20+lift/2,20+lift/2);
        else glyph(p,coin,found?26:27,18+i*23,43-lift,23+lift/2,23+lift/2);
    }
    // The carried Star Coin total is independent of the score and bag.
    int all=0;
    for(int i=1;i<=9;++i){int possible=0;all+=tally(r,i,possible);}
    glyph(p,p.numbered("WiyTotal",0),26,19,221,28,28);
    glyph(p,p.numbered("WiyTotal",1),12,39,222,22,22);
    int n=all>=100?3:all>=10?2:1;
    for(int i=0;i<3;++i){
        auto* digit=p.numbered("WiyTotal",2+i);
        if(i<n){
            int v=i+3==n?100:i+2==n?10:1;
            glyph(p,digit,(all/v)%10,56+i*16,221,25,26);
        }else p.show(digit,false);
    }
    bool active=focus!=0;
#if TWIN_HOUSE_EVENTS
    if(village::used(r,world,focus))active=false;
#endif
#if TWIN_FRIENDS
    if(!focus&&friends::gift())active=true;
#endif
#if TWIN_COIN_HUNT
    if(hunt::choice.open)active=true;
#endif
    auto* button=p.l->getPane("WiyButton");
    unsigned promptAge=mapFrames;
#if TWIN_MAP_ARRIVAL
    if(arrival::state.prompt)promptAge=mapFrames-arrival::state.prompt+95;
#endif
    if(free&&active&&promptAge>101&&promptAge<335)
        glyph(p,button,24,379,220-int((mapFrames/27)&1),29,29);
    else p.show(button,false);
}
}
