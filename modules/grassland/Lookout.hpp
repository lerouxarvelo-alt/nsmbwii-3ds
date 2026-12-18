#pragma once
// Follow the four authored stopping points. The enemy walks in place while
// the player browses the island. It turns and takes a step when a trip
// approaches the crossing, independently of time spent in the menu.
struct Lookout {
    int here,goal,heading,last,elapsed;
    unsigned stride;

    void reset(bool east){
        here=goal=east?2:1;
        last=-1;heading=elapsed=0;stride=0;
    }
    static int node(const Pixel* path,int x,int y){
        for(int i=0;i<4;i++)if(path[i].x==x&&path[i].y==y)return i;
        return -1;
    }
    static int eye(unsigned tick){
        const unsigned t=tick%180;
        if(t<29||t>=40)return 0;
        return t<31||t>37?1:2;
    }
    static int approach(int angle,int aim){
        int d=aim-angle;
        if(d>32768)d-=65536;
        if(d< -32768)d+=65536;
        int diff=d<0?-d:d;
        int step=diff/10;
        if(step<1024)step=1024;
        if(step>8192)step=8192;
        if(step>=diff)return aim;
        return (angle+(d<0?-step:step))&65535;
    }
    static int facing(const Pixel& from,const Pixel& to){
        if(to.y!=from.y)return to.y<from.y?32768:0;
        return to.x<from.x?49152:16384;
    }
    int frame(unsigned clock)const{
        int h=heading>32768?65536-heading:heading;
        int pose=(stride/24)%8;
        if(h<3000){
            int lid=eye(clock);
            if(lid)return 24+2*(lid-1)+(pose>=4);
            return pose;
        }
        if(h<7800)return 28;
        if(h<12900)return 29;
        if(h<19000)return 8+pose;
        if(h<24000)return 30;
        if(h<29500)return 31;
        return 16+pose;
    }
    void tick(Actor& a,const Patrol& p,int nx,int ny){
        const auto* path=waypoints+p.start;
        int stop=node(path,nx,ny);
        if(stop!=last&&stop>=0&&here==goal){
            // Step only along a perimeter edge. At a diagonal approach,
            // take the nearer end of the current column before turning.
            if(stop!=here)goal=(stop^here)==2?here^1:stop;
            else goal=here==0?1:here==3?2:3-here;
            elapsed=0;
        }
        last=stop;
        const auto& begin=path[here];
        const auto& finish=path[goal];
        int aim=here==goal?0:facing(begin,finish);
        heading=approach(heading,aim);
        bool moving=here!=goal&&heading==aim;
        if(moving)elapsed+=9;
        if(elapsed>=240){elapsed=0;here=goal;}
        const auto& from=path[here];
        a.x=(from.x*(240-elapsed)+finish.x*elapsed+120)/240;
        a.y=(from.y*(240-elapsed)+finish.y*elapsed+120)/240;
        a.left=heading>32768;
        a.visible=true;
        a.group=p.id;
        stride+=moving?14:4;
        a.cell=(stride/24)%8;
    }
};
