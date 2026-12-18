#pragma once

namespace wii_remote {

// Coordinates describe the pivot of the path carrier. 8-5's pivot
// follows the rail under the floor at both changes of elevation.
struct Point { unsigned short x,y; };
static constexpr Point first[]={
    {696,448},{1624,448},{1688,416},{2056,416},
};
static constexpr Point second[]={
    {2280,416},{2616,416},{2680,384},{2824,384},{2888,448},
    {3192,448},{3224,432},{3512,432},{3528,424},{3576,344},
    {3592,336},{3624,336},{3656,432},{3848,432},
    {3880,416},{3912,416}, // 64 pixels of drop space before the red pipe.
};

template<unsigned N>
static float height(const Point (&path)[N],float x) {
    if(x<path[0].x)return path[0].y;
    for(unsigned i=1;i<N;++i) {
        auto a=path[i-1],b=path[i];
        if(x<=b.x)return a.y+(x-a.x)*float(b.y-a.y)/(b.x-a.x);
    }
    return path[N-1].y;
}

struct Trolley {
    float x,y,speed;
    bool started;

    // The original daRemoLiftLine timer seeks 1.35 px/frame with
    // 0.071 acceleration. Gold keeps an unattended lift in view when
    // the camera advances, so a missed jump can still be recovered.
    template<unsigned N>
    void tick(const Point (&path)[N],float camera,bool riding,bool ahead,bool back) {
        const float origin=path[0].x,end=path[N-1].x;
        if(x<origin || x>end) {
            x=origin;
            speed=0;
            started=false;
        }
        if(riding || x<camera-74)started=true;
        if(started) {
            float target=(camera-x)*.03125f;
            if(target>.82f)target=.82f;
            if(target<-.48f)target=-.48f;
            if(riding && ahead!=back)target=ahead?1.35f:-1.35f;
            if(!riding && speed>=.95f)target=.95f;
            if(speed<target-.071f)speed+=.071f;
            else if(speed>target+.071f)speed-=.071f;
            else speed=target;
            x+=speed;
            if(x<camera-92.f)x=camera-92.f;
            if(x>camera+92.f)x=camera+92.f;
            if(x<origin)x=origin;
            if(x>end)x=end;
        }
        y=height(path,x);
    }
};
}
