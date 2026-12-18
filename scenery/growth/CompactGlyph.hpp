#pragma once
// Apply only to default, top-screen map UI blits. Explicit texture sizes
// (avatars, routes, scenery) and all bottom-screen coordinates are unchanged.
namespace compact_glyph {
static int rebase(int& u,int& v){
    if(v==146&&u==192){u=124;v=66;}  // Missing Star Coin
    else if(v>=176)v-=84;            // HUD panels
    else if(v>=144){v-=144;return 32;}
    else if(v>=116)v-=52;            // Route markers and buttons
    else if(v>=60)v-=36;             // Course names
    return 128;
}
}
