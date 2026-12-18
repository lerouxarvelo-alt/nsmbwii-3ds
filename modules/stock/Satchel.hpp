#pragma once
// Quantities are stored per save. The optional unlimited course picker
// never consults or writes these counters.
namespace satchel {
enum Kind : u8 { Mushroom, Fire, Ice, Penguin, Propeller, Mini, Star, Length };
static constexpr unsigned starIndex=38;
static bool hasStar(const Record& r){return r.events[starIndex]!=0;}
static void grant(Record& r,int kind,int n=1){
    if(kind>=0&&kind<Length)r.stock[kind]=u8(bound(r.stock[kind]+n,0,99));
}
static int fromReserve(u8 n,u8 form){
    return n==0?Mushroom:n==1?int(Fire)+form:n==2?Star:n==4?Mini:-1;
}
static bool use(Record& r,int choice,bool suits){
    if(choice<0||choice>=Length||!r.stock[choice])return false;
    if(choice==Star){
        if(hasStar(r))return false;
        r.events[starIndex]=1;
    }else{
        if(choice==Mushroom&&r.ordinary!=0&&r.ordinary!=3)return false;
        int power=choice==Mini?3:choice==Mushroom?1:2;
        int suit=choice>=Ice&&choice<=Propeller?choice-int(Fire):0;
        if((suit&&!suits)||(power==r.ordinary&&suit==r.costume))return false;
        r.ordinary=u8(power);r.costume=u8(suit);
    }
    --r.stock[choice];
    return true;
}
static bool isStarHouse(int w,int s){return s==28||(s==29&&(w==4||w==7));}
static int landReward(Record& r,int w,int s,bool ring,bool won){
    if(!won)return -1;
    if(encounters::arena(s)){
        if(!ring)return -1;
        grant(r,Mushroom,3);
        return Mushroom;
    }
    return -1;
}
}
