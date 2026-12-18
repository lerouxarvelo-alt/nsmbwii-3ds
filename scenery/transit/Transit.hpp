#pragma once
// Include in the map namespace before Trip. All positions come from Routes.hpp.
namespace transit {
// World 9 uses one coin gate per course. Its permission graph is a star,
// but its roads share junctions. Change legs where the physical paths meet.
template<class Trip>
static void join(Trip& t){
    if(t.cursor!=1 || t.legs[1]>=0 || t.legs[0]<=0)return;
    int source=-t.legs[1]-1,target=t.legs[0]-1;
    const Region& g=land(9);
    if(source<g.link||source>=g.link+g.nlinks||target<g.link||target>=g.link+g.nlinks)return;
    const Link& a=links[source];
    const Link& b=links[target];
    int i=a.len-1-t.point;
    if(i<1||i>=b.len-1)return;
    const Point& p=paths[b.path+i];
    if(t.x==p.x&&t.y==p.y){t.cursor=0;t.point=i;}
}

static bool preferLink(int world){return world!=9;}

// Gold renders a frame for every tick on this map. Leave 20 ticks to
// enter and exit, with a smooth 40-tick pan between the two openings.
static constexpr int duration=80;
struct Transfer {
    const Point* a;
    const Point* b;
    int tick;
    bool pipe;
    bool active()const{return a!=nullptr;}
    int edge()const{return tick<duration/2?tick:duration-tick;}
    bool hidden()const{return active()&&edge()>=20;}
    bool sound()const{return active()&&pipe&&(tick==8||tick==duration-20);}
    bool sink()const{return active()&&pipe&&edge()>=8;}
    int depth()const{return 3*(edge()-8);}
    int lift()const{
        int n=edge();
        return n>=8?12:(6*n+3*n*(8-n))/4;
    }
    int slide()const{
        int y=tick<duration/2?a->y:b->y;
        return (y<150?-5:5)*edge();
    }
};

// Only a generated transfer has duration 80. No additional runtime state
// survives an interrupted journey or a switch between map layouts.
template<class Trip>
static Transfer transfer(const Trip& t){
    if(!t.active||t.steps!=duration||!t.frame||t.cursor<0)return {};
    int id=t.legs[t.cursor];
    const Link& e=links[absInt(id)-1];
    if(t.point>=e.len-1)return {};
    int i=id>0?t.point:e.len-1-t.point;
    const Point* a=paths+e.path+i;
    const Point* b=id>0?a+1:a-1;
    if((id>0?b:a)->mode!=2)return {};
    // The snow link joins two pieces of a continuous hill. The secret
    // exits in the desert and the mountains use vertical pipe mouths.
    return {a,b,t.frame,e.from!=Tower};
}
template<class Trip>
static void camera(const Trip& t,int& x,int& y){
    const auto v=transfer(t);
    if(!v.hidden())return;
    int n=v.tick-20;
    int f=n*n*(120-2*n);
    x=(v.a->x*(64000-f)+v.b->x*f+32000)/64000;
    y=(v.a->y*(64000-f)+v.b->y*f+32000)/64000;
}
}
