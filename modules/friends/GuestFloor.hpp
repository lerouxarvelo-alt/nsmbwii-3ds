#pragma once
// A thrown guest uses tile collision. The mushroom caps live on actor lines,
// so test the same three lines at the previous and current foot positions.
// All coordinates are in game units, positive Y up. No actor pointers escape.
namespace guest_support {
struct Floor {
    float fromX, fromY, x, y;
    bool riding, wasSolid;
    bool contact=false;
    float height=0;

    // The two outer foot sensors are half a unit inside the 6-unit hitbox.
    static float distance(float dx) {
        float offset=(dx<0?-dx:dx)-5.5f;
        return offset>0?offset:0;
    }
    static float edge(float d,float half,float run,float drop) {
        return d<=half || !run ? 0.f : (d-half)*(drop/run);
    }
    void line(float cx,float last,float now,float half,float run=0,float drop=0) {
        float d=distance(x-cx);
        if(d>half+run)return;
        float top=now-edge(d,half,run,drop);
        float prev=distance(fromX-cx);
        bool inside=prev<=half+run;
        float old=last-edge(inside?prev:d,half,run,drop);
        // Never lift a passenger through a cap from below. Follow a moving
        // line downhill even when its speed exceeds one tick of gravity.
        if(fromY<old-.03125f)return;
        bool seated=riding&&inside&&fromY<=old+.03125f;
        if(y>top && (wasSolid||!seated))return;
        if(!contact||top>height){contact=true;height=top;}
    }
};
}
