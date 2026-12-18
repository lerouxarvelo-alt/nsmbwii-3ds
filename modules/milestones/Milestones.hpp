#pragma once
// Pause-free map announcements. The only persistent state is the normal
// Star Coin bitfield, so a repeated clear cannot award the fanfare twice.
namespace milestones {
struct Report {
    int previous;
    int worldNumber;
    bool gained,complete,collection;
    void begin(const Record& r,int region){
        int total;
        previous=tally(r,region,total);
        worldNumber=region;
        gained=complete=collection=false;
    }
    void end(const Record& r,int region){
        if(region!=worldNumber)return;
        int total;
        int current=tally(r,region,total);
        gained=current>previous;
        if(!gained||current!=total)return;
        complete=true;
        collection=true;
        for(int w=1;w<=9;++w)if(!allCoins(r,w)){collection=false;break;}
    }
    int lift(int i,int tick)const{
        int age=tick-84-8*i;
        if(!gained||age<0||age>=24)return 0;
        return (age*(24-age)+12)/24;
    }
};
static Report report;
static int required;
static void reset(const Record& r,int region){required=0;report.begin(r,region);}
static void locked(int w,int s){required=(w==9&&s>=1&&s<=8)?s:0;}
static void play(unsigned tick,bool changing){
    if(!report.complete||tick!=110||changing)return;
#if TWIN_MUSIC
    wii_music::starCoins(report.collection);
#else
    feedback(0x0100041d);
#endif
}
static void message(Panes& p,unsigned timer) {
    auto* hint=p.l->getPane("WiyHint");
    auto* n=p.l->getPane("WiyRequired");
    if(timer){
        if(required){
            p.tile(hint,82,126,155,240,141,16);
            p.blit(n,216,126,20*required,0,20,22,14,16,256,128);
        }else{
            p.tile(hint,109,126,52,240,102,16);
            p.show(n,false);
        }
    }else{
        p.show(n,false);
        p.show(hint,false);
    }
}
}
