#pragma once
namespace hunt {
static bool input(Pad p){
    if(choice.cursor>=stages)choice.cursor=0;
    if(!choice.open){
        if(!(p.hit&Y)&&!(p.tap&&p.y>=205&&p.x>=167&&p.x<245))return false;
        choice.open=true;
        errorTimer=prizeText=0;
        feedback(0x01000427);
        return true;
    }
    if((p.hit&(B|Y))||(p.tap&&(p.y>=205||p.y<37))){
        choice.open=false;
        feedback(0x01000429);
        return true;
    }
    int dx=int(bool(p.hit&(Right|R)))-int(bool(p.hit&(Left|L)));
    if(dx&&stages>1){choice.shift(dx);feedback(0x010003f8);}
    bool go=p.hit&(A|Start);
    if(p.tap&&p.y>=77&&p.y<133&&p.x>=10&&p.x<310){
        go=choice.pick(int(p.x>=70)+int(p.x>=130)+int(p.x>=190)+int(p.x>=250));
        if(!go)feedback(0x010003f8);
    }
    if(go||(p.tap&&p.y>=141&&p.y<194&&p.x>=72&&p.x<248)){
        stage=file;
        enterDelay=18;
        feedback(0x0100041d);
    }
    return true;
}
static void arrive(Record& r,PlayerStateData* ps,bool won,u16 best,u8 missed){
    u8 stars=0;
    if(ps)for(int j=0;j<3;++j)if(ps->collectionCoins[j]>=0)stars|=1<<j;
    r.misses[choice.cursor][file]=missed;
    finish(r,choice.cursor,won,best,stars);
    trace("coin hunt",choice.world(),won,best,stars);
    choice.open=true;
}
}
