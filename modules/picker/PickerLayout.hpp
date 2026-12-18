#pragma once
// Gold draws StarCoin_00 and StarCoin_01 as separate layouts above the
// score display. Move their art off screen during selection. Restore only
// positions changed by this feature, preserving the native visibility,
// Star Coin progress, coin animation, and parent anchors.
namespace picker_layout {
static void show(m2d::EmbedLayoutBase_c* layout,bool enabled,bool open) {
    if(layout->layout.layoutSize.x!=320||!ScCourse::instance())return;
    const bool covering=enabled&&open;
    auto* key=layout->getPane("FrostKey");
    if(!key){
        if(!layout->getPane("P_MoonCoin_00"))return;
        const char* names[]={"P_MoonCoin_00","P_StarCoin_00","P_StarCoinL_00"};
        bool changed=false;
        for(auto* name:names)if(auto* child=layout->getPane(name)){
            if((child->translate.x==-576.f)==covering)continue;
            if(!changed)nngxWaitCmdlistDone();
            child->translate.x=covering?-576.f:0.f;
            changed=true;
        }
        if(changed)layout->isCmdListDirty=true;
        return;
    }
    auto* grid=layout->getPane("FrostPick");
    if(!grid)return;
    float button=enabled&&!open?-62.f:-480.f,menu=covering?-64.f:-480.f;
    if(key->translate.x==button&&grid->translate.x==menu)return;
    nngxWaitCmdlistDone();
    key->translate.x=button;
    grid->translate.x=menu;
    layout->isCmdListDirty=true;
}
}
