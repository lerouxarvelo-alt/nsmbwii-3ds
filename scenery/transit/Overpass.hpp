#pragma once

// The vertical lava stepping stones pass below the two sideways bridges.
// Replay just the overlapping strip of the active route texture above the actor.
namespace transit {
static void overpass(Panes& p){
    if(world!=8)return;
    auto* pane=p.l->getPane("WiyPier");
    if(trip.active&&trip.cursor>=0){
        const auto& edge=links[absInt(trip.legs[trip.cursor])-1];
        int gate=edge.from==2&&edge.to==7?3:edge.from==7&&edge.to==Ship?4:0;
        if(gate){
            const auto& m=route_events::maps[8];
            for(int i=0;i<m.count;++i){
                const auto& track=route_events::tracks[m.first+i];
                if(track.gateStage!=gate||track.gate!=1)continue;
                auto* cell=route_events::resolve(track);
                if(!cell||cell->w!=cell->du||trip.y<cell->y-6||
                   trip.y>cell->y+cell->h+40+trip.rise)break;
                int a=bound(trip.x-cell->x-20,0,cell->w);
                int b=bound(trip.x-cell->x+20,0,cell->w);
                if(a==b)break;
                p.blit(pane,cell->x+a-viewX,cell->y-viewY,cell->u+a,cell->v,
                       b-a,cell->dv,b-a,cell->h,m.width,m.height);
                return;
            }
        }
    }
    p.show(pane,false);
}
}
