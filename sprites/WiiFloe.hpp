#pragma once

// Wii ice platforms use a solid axis-aligned rectangle at the route
// position. Only the model sways. All logical Y values here grow downward.
namespace wii_floe {
struct Shape {
    const char* name;
    const char* path;
    unsigned bytes, vertices, width, height, mask;
    bool lowYaw;
};
struct Spin {
    short sine, cosine;
    float s() const {return sine*(1.f/32767);}
    float c() const {return cosine*(1.f/32767);}
};
struct Node {
    float x,y,speed;
};
struct Route {
    const Node* nodes;
    const Shape* shape;
    unsigned count,initial,key,area,zone;
    bool wobble;
    bool matches(unsigned stage,unsigned room,unsigned region) const {
        return key==stage && area==room && zone==region;
    }
};
struct State {
    const Route* route;
    float x,y,oldX,oldY,dx,dy;
    unsigned current, target, refresh, phase, layer;

    void steer() {
        const auto& n=route->nodes[target];
        float vx=n.x-x, vy=n.y-y;
        float scale=route->nodes[current].speed/__builtin_sqrtf(vx*vx+vy*vy);
        dx=vx*scale;
        dy=vy*scale;
        refresh=8;
    }
    void start(const Route& r,unsigned plane) {
        route=&r;
        current=r.initial;
        target=(current+1)%r.count;
        const auto& n=r.nodes[current];
        x=oldX=n.x;
        y=oldY=n.y;
        layer=plane;
        phase=1;
        steer();
    }
    void step() {
        oldX=x;
        oldY=y;
        x+=dx;
        y+=dy;
        // Advance after passing within a single increment of the node.
        // The route retains its fractional position when changing direction.
        const auto& n=route->nodes[target];
        float vx=n.x-x, vy=n.y-y, v=route->nodes[current].speed;
        if(vx*vx+vy*vy<v*v) {
            current=target;
            target=(target+1)%route->count;
            steer();
        } else if(!refresh)steer();
        else --refresh;
        phase=(phase+1)&127;
    }
    float half() const {return .5f*route->shape->width;}
    float center() const {return x+half();}
    float bottom() const {return y+route->shape->height;}

    template<class Mat> void pose(Mat& m,Spin rx,Spin ry,Spin rz,float z) const {
        // Pivot at the bottom centre, post-multiply Y, X and Z in that order.
        float sx=rx.s(),cx=rx.c(),sy=ry.s(),cy=ry.c(),sz=rz.s(),cz=rz.c();
        m[0][0]=cy*cz+sy*sx*sz;
        m[0][1]=sy*sx*cz-cy*sz;
        m[0][2]=sy*cx;
        m[1][0]=cx*sz;
        m[1][1]=cx*cz;
        m[1][2]=-sx;
        m[2][0]=cy*sx*sz-sy*cz;
        m[2][1]=cy*sx*cz+sy*sz;
        m[2][2]=cy*cx;
        m[0][3]=center();
        m[1][3]=-bottom();
        m[2][3]=z;
    }
};
constexpr unsigned count=14;
static State active[count];

// Supply both the present and previous upper edges to the optional frozen
// block and falling icicle systems. No actor pointer outlives this call.
template<class Output> static void decks(Output emit) {
    for(auto& b:active)if(b.route)
        emit(b.center(),b.y,b.oldX+b.half(),b.oldY,b.half(),b.layer);
}
} // namespace wii_floe
