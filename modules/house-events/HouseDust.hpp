#pragma once
// Include inside friends after FriendsData.inc. Coordinates and sizes are
// in the same W1 map pixels as the building. Panes applies camera zoom.
static inline void houseDust(Panes& p,int cx,int foot,int tick){
    constexpr unsigned ticks=sizeof(houseDustFrames)/sizeof(houseDustFrames[0]);
    static_assert(ticks==30,"Regenerate the Toad house particles");
    for(int i=0;i<11;++i){
        auto* pane=p.numbered("WiyPoof",i);
        if(!pane)continue;
        if(world!=1||unsigned(tick)>=ticks){
            p.show(pane,false);
            continue;
        }
        const auto& point=houseDustFrames[tick][i];
        const int side=point.size;
        if(!side||!point.alpha){
            p.show(pane,false);
            continue;
        }
        if(pane->alpha!=point.alpha){
            p.begin();
            pane->alpha=point.alpha;
        }
        p.blit(pane,cx+point.x-side/2,foot+point.y-side/2,
               28+20*(point.cell%5),36+14*(point.cell/5),20,14,side,side,128,64);
    }
}
