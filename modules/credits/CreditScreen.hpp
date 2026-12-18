#pragma once
namespace staff {
static bool screen(Panes& p){
    if(!active)return false;
    auto* base=p.l->getPane("WiyScore");
    if(!base){
        // Embedded reserve, radar and star-coin controls are separate layouts.
        if(p.l->layout.layoutSize.x==320.f){
            const char* layers[]={"N_All_00","N_Meter_00","N_StarCoin_00","N_ItemAll_00",
                                  "N_Mario_00","N_Luiji_00","P_MoonCoin_00","P_StarCoin_00","P_StarCoinL_00"};
            for(auto name:layers)p.show(name,false);
        }
        if(p.l->layout.layoutSize.x==400.f){
            p.show("N_CoinAll_00",false);
            p.show("N_TimerAll_00",false);
        }
        return false;
    }
    p.move(base,0,0,320,240);
    unsigned peak=best();
    for(int i=0;i<5;++i){
        int x=i==4?239:84+(i&1)*152;
        int y=i==4?11:63+(i/2)*66;
        unsigned value=i==4?recordScore:score[i];
        for(int j=3;j>=0;--j){
            p.tile(p.numbered("WiyTally",i*4+j),x+j*15,y,331+18*(value%10),1,15,24);
            value/=10;
        }
        if(i==4)break;
        auto* b=p.numbered("WiyBadge",i);
        if(complete?score[i]==peak:i==int(local))
            p.tile(b,x-28,y-24,329,complete?199:176,50,21);
        else p.show(b,false);
    }
    auto* label=p.l->getPane("WiyRecord");
    if(complete&&peak>recordScore)p.tile(label,163,10,328,226,147,23);
    else p.show(label,false);
    return true;
}
}
