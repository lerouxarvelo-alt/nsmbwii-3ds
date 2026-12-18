#pragma once
// Each Coin Battle file is keyed by a world and file 20. This is a
// single-player challenge. Map location never follows the chosen file.
namespace hunt {
// The World 1 preset deliberately omits W02-20 through W05-20.
#if TWIN_WORLD_ONE
constexpr int stages=1;
#else
constexpr int stages=5;
#endif
constexpr int file=20;
struct Selection {
    bool open;
    u8 cursor; // index in the installed set
    int world()const{return cursor+1;}
    void shift(int n){cursor=(cursor+n+stages)%stages;}
    bool pick(int cell){
        if(unsigned(cell)>=stages)return false;
        if(cursor==cell)return true;
        cursor=u8(cell);
        return false;
    }
};
static Selection choice;
static int hits(u8 flags){
    return ((flags>>2)&1)+((flags>>3)&1)+((flags>>4)&1);
}
static int picked(const Record& r){
    int n=0;
    for(int i=0;i<stages;++i)n+=hits(r.flags[i][file]);
    return n;
}
static void finish(Record& r,int index,bool win,unsigned coins,u8 stars){
    if(!win||unsigned(index)>=stages)return;
    auto& best=r.best[index][file];
    if(coins>best)best=coins>65535?65535:coins;
    r.flags[index][file]|=1|((stars&7)<<2);
}
}
