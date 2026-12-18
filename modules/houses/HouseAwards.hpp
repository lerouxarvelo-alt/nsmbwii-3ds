#pragma once
// Included in campaign after Satchel.hpp. No items touch the native item
// slot during a house, even when its contents happen to match the award.
struct HouseAwards {
    unsigned key;
    bool ready;
    unsigned char quantity[satchel::Length];
    unsigned char lives;
    void begin(unsigned entry) {
        *this={};
        key=entry;
    }
    void add(int k,int amount=1) {
        if(k>=0&&k<satchel::Length) {
            if(k>=satchel::Ice&&k<=satchel::Propeller&&!customSuit(k-1))
                k=satchel::Fire;
            quantity[k]=u8(bound(quantity[k]+amount,0,99));
        }
    }
    int finish(Record& r,unsigned returningKey,bool won,unsigned& bonusLives) {
        int last=-1;
        bonusLives=0;
        if(ready&&key&&key==returningKey&&won) {
            for(int i=0;i<satchel::Length;++i)if(quantity[i]){
                satchel::grant(r,i,quantity[i]);
                last=i;
            }
            bonusLives=lives;
        }
        *this={};
        return last;
    }
};
static HouseAwards awards;
