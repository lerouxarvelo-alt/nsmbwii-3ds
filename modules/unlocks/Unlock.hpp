#pragma once
// Animation-only state. Unlock flags are written before the presentation,
// so leaving the map or skipping an animation cannot lose the new route.
namespace opening {
struct Frame {int x,y;};
static unsigned available(const Record& record,int world) {
    const auto& g=land(world);
    unsigned mask=0;
    for(int k=1;k<g.count;++k)if(unlocked(record,world,stop(g,k).id))mask|=1u<<k;
    return mask;
}
struct Trail {
    unsigned entry,distance;
    static int length(const Point& a,const Point& b){
        // Pipe edges are cuts between scenes. They should not have a trail
        // drawn over the unrelated scenery between their endpoints.
        if(b.mode==2)return 12;
        int dx=absInt(a.x-b.x),dy=absInt(a.y-b.y);
        return 1+(dy>dx?dy+dx/2:dx+dy/2);
    }
    void reset(unsigned id){
        entry=id;distance=0;
        auto& e=links[id];
        for(int i=1;i<e.len;++i)distance+=length(paths[e.path+i-1],paths[e.path+i]);
    }
    Frame at(int frame)const{
        const auto& e=links[entry];
        int pos=bound(frame,0,54)*int(distance)/54;
        for(int i=1;i<e.len;++i){
            auto& a=paths[e.path+i-1];auto& b=paths[e.path+i];
            int len=length(a,b);
            if(pos>len){pos-=len;continue;}
            if(b.mode==2)return pos>5?Frame{b.x,b.y}:Frame{a.x,a.y};
            float f=float(pos)/len;
            float jump=b.mode==1?f*(1.f-f)*38:0;
            return {int(a.x+f*(b.x-a.x)+.5f),int(a.y+f*(b.y-a.y)-jump+.5f)};
        }
        auto& end=paths[e.path+e.len-1];
        return {end.x,end.y};
    }
};
struct Reveal {
    unsigned newly;
    int count,origin,style,tick;
    Trail path[4];
    enum {None,Route,Launch,SwitchPress,WorldClear,Fortress};
    void clear(){count=style=tick=0;newly=0;}
    bool target(unsigned index)const{return newly&(1u<<index);}
    bool visible()const{return style!=None&&tick<110;}
    bool launch()const{return style==Launch&&tick>=28;}
    int arc()const{
        if(launch())return 10+(tick-28)*6;
        if(tick>=22||!visible())return 0;
        return int(tick*(22-tick))/8;
    }
    void begin(const Record& r,int w,int from,unsigned before){
        clear();origin=from;
        newly=available(r,w)&~before;
        if(from==Canon){style=Launch;return;}
        if(from==Switch){style=SwitchPress;return;}
        if(!newly){if(from==finish(w))style=WorldClear;else if(from==Tower||from==Castle)style=Fortress;return;}
        const auto& g=land(w);
        for(int i=g.link;i<g.link+g.nlinks&&count<4;++i){
            auto& e=links[i];
            if(e.from!=from||!gateOpen(r,w,e))continue;
            int dst=indexOf(g,e.to);
            if(dst>0&&target(dst))path[count++].reset(i);
        }
        if(count)style=Route;
    }
    Frame aim(Frame home)const{
        if(!count||tick<=14||tick>=106)return home;
        Frame point=path[0].at(tick-14);
        float f=tick<77?1.f:(106-tick)/29.f;
        f=f*f*(3.f-2.f*f);
        return {home.x+int((point.x-home.x)*f*.85f),home.y+int((point.y-home.y)*f*.85f)};
    }
};
}
static opening::Reveal reveal;
