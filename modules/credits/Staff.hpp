#pragma once
// Included inside the map adapter. A credit run cannot alter the current
// course, the map totals, the equipped suit, the reserve or the coin purse.
namespace staff {
static constexpr int course=42;
static bool active;
static unsigned count,recordScore,score[4],local;
static bool complete;
static void start(const Record& r){
    active=true;complete=false;count=0;recordScore=r.best[0][course];
    local=0;
    for(auto& n:score)n=0;
}
static unsigned best(){
    unsigned v=0;
    for(auto n:score)if(n>v)v=n;
    return v;
}
static void end(Record& r){
    count=best();
    if(count>recordScore)r.best[0][course]=count>65535?65535:count;
    active=false;
}
static void label(wchar_t* out){
    const wchar_t* title=complete?L"BEST ":L"ROLL ";
    for(int i=0;i<5;++i)out[i]=title[i];
    int value=complete&&recordScore>count?recordScore:count;
    for(int i=8;i>=5;--i){out[i]=wchar_t(0xff10+value%10);value/=10;}
    out[9]=0;
}
}
