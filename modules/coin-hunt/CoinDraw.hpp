#pragma once
// Reuse existing board panes so there is no extra map heap residency.
namespace hunt {
static void draw(Panes& p,const Record& r){
    for(int i=0;i<9;++i){
        p.show(p.numbered("WiyWorld",i),false);
        p.show(p.numbered("WiyLock",i),false);
    }
    p.show("WiyCurrent",false);
    for(int j=0;j<15;++j){
        auto* frame=p.numbered("WiySlot",j);
        auto* text=p.numbered("WiyLabel",j);
        auto* stars=p.numbered("WiyCoins",j);
        if(j>=stages){p.show(frame,false);p.show(text,false);p.show(stars,false);continue;}
        int x=11+j*60,y=84;
        auto bits=r.flags[j][file];
        int skin=choice.cursor==j?3:bits&1?2:1;
        p.tile(frame,x,y,322+62*(skin%3),42*(skin/3),59,39);
        legend(p,text,j+1,x+6,y+1,true);
        p.blit(stars,x+15,y+20,32*((bits>>2)&7),48,32,12);
    }
    p.blit(p.numbered("WiyLabel",5),53,45,100,99,84,15,120,22);
    p.blit(p.numbered("WiyLabel",6),181,45,226,24,24,24,21,21);
    int n=picked(r);
    for(int j=0;j<4;++j){
        int d=j==0?n/10:j==1?n%10:j==2?(stages*3)/10:(stages*3)%10;
        p.blit(p.numbered("WiyLabel",7+j),204+13*j+(j>1?10:0),45,20*d,24,20,20,16,21);
    }
    p.blit(p.numbered("WiyLabel",11),230,45,240,99,16,15,12,22);
    auto& best=r.best[choice.cursor][file];
    p.blit(p.numbered("WiyLabel",12),90,136,184,99,56,15,67,18);
    p.blit(p.numbered("WiyLabel",13),85,166,100,114,150,14,150,17);
    for(int j=0,v=best;j<5;++j,v/=10)
        p.blit(p.numbered("WiyCoins",j+5),214-j*14,133,20*(v%10),0,20,23,17,22);
}
}
