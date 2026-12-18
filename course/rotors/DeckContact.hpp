#pragma once
#include "IceCore.hpp"

// Current and preceding line endpoints, in the same world units as the
// player. The ice stays upright. Its uphill lower corner touches the deck,
// constrained to the actual overlap when the ice overhangs an edge.
namespace wii_rotor {
struct Segment {
    float ax,ay,bx,by;
    void translate(float x,float y) {ax+=x;bx+=x;ay+=y;by+=y;}
    float x(float t) const {return ax+t*(bx-ax);}
    bool floor(float center,float radius,float& height,float& along) const {
        const float width=bx-ax;
        if(!(width>1 && width<112 && center+radius>=ax && center-radius<=bx))return false;
        const float high=center+(by>ay?radius:-radius);
        along=ice::clamp((high-ax)/width,0,1);
        height=ay+along*(by-ay);
        return true;
    }
};
// The Wii projectile uses point sensors at its foot, head and sides.
// Its wider enemy hit envelope must never be used to test platforms.
struct ShotContact {
    ice::Shot& s;
    float playerX;
    float top=0;
    bool landed=false,blocked=false;

    void floor(float height) {
        if(!landed || height>top)top=height;
        landed=true;
    }
    void deck(const Segment& prev,const Segment& now) {
        const float oldX=s.body.x-s.dx;
        float line,t;
        // The release query looks down from center + 10. If a slanted
        // platform intersects the opening hand, start at line + 4 (the
        // body here stores the bottom, three pixels below the center).
        if(s.life==124 && now.floor(oldX,0,line,t) &&
           line>=s.body.y && line<s.body.y+13.f)s.body.y=line+1.f;
        if(!now.floor(s.body.x,0,line,t))return;
        // A one-way line has no side or underside. Test the new center
        // against the source ride window, including uphill travel.
        const float gap=s.body.y+s.dy-line;
        if(gap>1.f || gap< -8.f)return;
        float old;
        if(prev.floor(oldX,0,old,t)) {
            if(s.life!=124 && s.body.y<old)return;
            if(s.dy>0 && gap>=s.body.y-old)return;
        } else if(s.dy>0)return;
        floor(line);
    }

    // RectCollider stores clockwise edges. Test the sensor facing each
    // edge against both poses so the swinging box can move into a shot.
    void edge(const Segment& prev,const Segment& now) {
        const float dx=now.bx-now.ax,dy=now.by-now.ay;
        const bool horizontal=ice::absval(dx)>=ice::absval(dy);
        const float px=horizontal?0.f:(dy>0?s.body.r:-s.body.r);
        const float py=horizontal?(dx>0?0.f:s.body.h):s.body.h*.5f;
        const float x=s.body.x+px,y=s.body.y+py;
        // Include the opening glove's reach across a solid face.
        const float x0=(s.life==124 && !horizontal?playerX:s.body.x-s.dx)+px;
        const float prior=(prev.bx-prev.ax)*(y-prev.ay)-(prev.by-prev.ay)*(x0-prev.ax);
        const float next=dx*(y+s.dy-now.ay)-dy*(x-now.ax);
        if(!(prior>=0 && next<=0 && prior>next))return;
        const float t=prior/(prior-next);
        const float along=horizontal?x0+t*(x-x0):y+t*s.dy;
        const float a=horizontal?prev.ax+t*(now.ax-prev.ax):prev.ay+t*(now.ay-prev.ay);
        const float b=horizontal?prev.bx+t*(now.bx-prev.bx):prev.by+t*(now.by-prev.by);
        if(along<ice::minf(a,b) || along>ice::maxf(a,b))return;
        if(horizontal && dx>0)floor(now.ay+dy*ice::clamp((x-now.ax)/dx,0,1));
        else blocked=true;
    }
    int resolve() {
        if(blocked)return -1;
        if(!landed)return 0;
        s.body.y=top;
        return 1;
    }
};

struct Contact {
    float x,y;
    bool found;

    void test(const Segment& prev,const Segment& now,const ice::Block& b,float drop) {
        using namespace ice;
        if(!(absval(prev.ax-now.ax)<12 && absval(prev.ay-now.ay)<12 &&
             absval(prev.bx-now.bx)<12 && absval(prev.by-now.by)<12))return;
        const float radius=b.body.r-.5f;
        const float slide=b.phase==Phase::Sliding?b.dx:0;
        float prior,along;
        if(!prev.floor(b.body.x-slide,radius,prior,along))return;
        const float gap=b.body.y-prior;
        const bool fresh=b.phase==Phase::Rest && b.time>=lifetime-1;
        const bool standing=(b.phase==Phase::Rest || b.phase==Phase::Sliding) &&
                            b.dy==0 && absval(gap)<=(fresh?4.25f:1.f);
        // Orthogonal passage from below is permitted on a one-way deck.
        if(!standing && gap<-.25f)return;
        const float next=b.body.x+(standing?now.x(along)-prev.x(along):0);
        float height;
        if(!now.floor(next,radius,height,along) || (!standing && b.body.y+drop>height))return;
        if(found && y>=height)return;
        x=next;
        y=height;
        found=true;
    }

    template<class World> int resolve(World& w,ice::Block& b) const {
        using namespace ice;
        if(!found)return 0;
        const float dx=x-b.body.x,rise=y-b.body.y;
        if(dx && !Sim::wall(w,b.body,dx))b.body.x=x;
        if(rise>0 && Sim::ceiling(w,b.body,rise) && !Sim::ceiling(w,b.body,0))return -1;
        if(rise<0 && Sim::floorAt(w,b.body,rise))return 0;
        b.body.y=y;
        b.dy=0;
        if(b.crashOnFall && b.dropHeight-y>=23.5f)return -1;
        b.crashOnFall=false;
        if(b.phase!=Phase::Sliding)b.phase=Phase::Rest;
        return 1;
    }
};
}
