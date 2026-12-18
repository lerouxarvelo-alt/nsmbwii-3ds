#pragma once
// Kept inside the campaign namespace. Save version 2 has reserved bytes
// 40..48 for requests, 49..57 for temporary Start houses.
namespace friends {
struct StopInfo {u16 key,area,x,depth;};
static constexpr StopInfo sites[]={
#include "GuestStops.inc"
};
static const StopInfo* site(unsigned key){
    for(auto& s:sites)if(s.key==key)return &s;
    return nullptr;
}
static int house(const Record& r,int w){
    if(w<1||w>9)return 0;
    unsigned id=r.events[48+w];
    return id<4?int(id):0;
}
static int houseStage(int kind){return kind==1?27:kind==2?26:kind==3?28:0;}
static int houseKind(unsigned t){
    t%=10;
    return !t?0:t<4?2:t<7?1:3;
}
// SMNE01 Rev 2 records the ones digit as the number of single-player
// fireworks, with a last digit of zero converted to one. Map actor IDs
// 636, 635 and 637 select green, red and Star at the 3 and 9 thresholds.
static unsigned bursts(unsigned t){return t%10?t%10:1;}
static int rescueHouse(unsigned t){
    const unsigned n=bursts(t);
    return n<3?2:n==9?3:1;
}
static int target(const Record& r,int w){
    if(w<1||w>9)return 0;
    unsigned s=r.events[39+w];
    return s&&s<10&&site(w*256+s)?int(s):0;
}
static void schedule(Record& r,int w,int justCleared){
    if(w<1||w>9||target(r,w)||house(r,w))return;
    if(!(r.flags[0][3]&3)&&w==1)return;
    // Keep rescued guests out of the rotation until every currently
    // available host has been helped. Avoid picking the just-played stop.
    int next=0,score=-1;
    for(auto& s:sites) {
        if(s.key/256!=unsigned(w))continue;
        int level=s.key&255;
        u8 f=r.flags[w-1][level];
        if(!(f&3)||!unlocked(r,w,level))continue;
        int priority=((f&32)?0:2)+(level!=justCleared);
        if(priority>score){score=priority;next=level;}
    }
    if(next)r.events[39+w]=u8(next);
}
struct Visit {
    unsigned key;
    bool carried,found,small,lost,finished,rewardRoom;
    unsigned remaining;
    void start(unsigned course,bool houseVisit){
        *this={};
        key=course;
        rewardRoom=houseVisit;
    }
    bool active()const{return key&&!rewardRoom&&!lost&&!finished;}
    bool damage(){
        if(!active()||!found)return false;
        if(small){lost=true;carried=false;}else small=true;
        return true;
    }
    bool reach(unsigned time){
        if(!active()||!found||!carried)return false;
        remaining=time;
        finished=true;
        return true;
    }
    int lives()const{return finished?(small?1:3):0;}
    unsigned fireworks()const{
        if(!finished)return 0;
        return (key>>8)==1?bursts(remaining):remaining%10;
    }
};
static Visit visit;
static bool freshHouse;
static void prepare(Record& r,int w,int s,bool atGate){
    bool bonus=atGate&&s&&s==houseStage(house(r,w));
    bool request=s>0&&s==target(r,w);
    visit.start(bonus||request?unsigned(w*256+s):0,bonus);
}
static int complete(Record& r,int w,int s,bool won) {
    freshHouse=false;
    if(visit.key!=unsigned(w*256+s)||!won)return 0;
    if(visit.rewardRoom){
        if(houseStage(house(r,w))==s)r.events[48+w]=0;
        return 0;
    }
    if(!visit.finished||target(r,w)!=s)return 0;
    r.events[39+w]=0;
    r.flags[w-1][s]|=32;
    int gift=w==9?0:w==1?rescueHouse(visit.remaining):houseKind(visit.remaining);
    if(gift){
        r.events[48+w]=u8(gift);
        freshHouse=true;
    }
    return visit.lives();
}
}
