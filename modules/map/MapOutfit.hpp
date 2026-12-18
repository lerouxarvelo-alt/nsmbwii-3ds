#pragma once
namespace campaign {
static void bridgeOutfit(bool entering){
    static outfit::Form goldSuit,goldPocket;
    if(entering){goldSuit=retained;goldPocket=pocket.stored;}
    retained=entering?outfit::Plain:goldSuit;
    pocket.finishRoom();pocket.replace(entering?outfit::Plain:goldPocket);
}
static void takeOutfit(Record& r){
    r.costume=r.ordinary==2?unsigned(retained):0;
    r.item=unsigned(pocket.stored);
}
static void giveOutfit(const Record& r){
    retained=(r.ordinary==2&&customSuit(r.costume))?outfit::Form(r.costume):outfit::Plain;
    pocket.finishRoom();
    pocket.replace(customSuit(r.item)?outfit::Form(r.item):outfit::Plain);
}
}
