#pragma once
// No renderer, SDK globals or PlayerObject in the game rules. Coordinates
// use course X and positive depth below the top of the stage.
namespace blast {
struct Point { unsigned short x,y,end; };
struct Route { unsigned short first,count,length; };
struct Orb { unsigned short route,offset; short step; unsigned short value; };
struct Room { unsigned short route,routes,first,count,cannons[4]; };
struct Vec { float x,y; };
struct Layout {
    const Point* points;
    const Route* rails;
    const Orb* orbs;
    const Room* room;
    const short (*angle)[2];
};
struct Balloon {
    Vec center;
    int phase;
    unsigned char popped;
    void place(const Point* points,const Route& rail){
        auto* path=points+rail.first;
        unsigned low=0,high=rail.count;
        while(low+1<high){
            unsigned mid=(low+high)/2;
            if(path[mid-1].end<=phase)low=mid;
            else high=mid;
        }
        int before=low?path[low-1].end:0;
        auto& a=path[low];auto& b=path[low+1==rail.count?0:low+1];
        float f=float(phase-before)/float(a.end-before);
        center={(a.x+f*(int(b.x)-a.x))/16.f,(a.y+f*(int(b.y)-a.y))/16.f};
    }
    void advance(const Layout& data,const Orb& orb){
        if(popped){
            if(popped<63)++popped;
            return;
        }
        auto& rail=data.rails[orb.route];
        phase+=orb.step;
        if(phase<0)phase+=rail.length;
        if(phase>=rail.length)phase-=rail.length;
        place(data.points,rail);
    }
};

enum Phase { Walk, Enter, Aim, Fire, Land, Finish };
struct Flight {
    Layout data;
    Balloon targets[14];
    Vec player,launch,velocity;
    Phase phase;
    unsigned age,elapsed,hitCount,score;
    int wheel,selected;
    bool done;
    static constexpr float floor=432.f;
    static constexpr float axis=floor-7.5f;
    static constexpr float radius=10.5f;
    float cannon(int i)const{return data.room->cannons[i]/16.f;}
    int nearby(float x,float bottom)const{
        if(bottom<floor-34||bottom>floor+3)return -1;
        for(int j=0;j<4;++j)if(x>cannon(j)-21&&x<cannon(j)+21)return j;
        return -1;
    }
    Vec direction()const{
        auto* v=data.angle[70+wheel];
        return {v[0]*(1.f/32767),-v[1]*(1.f/32767)};
    }
    void start(const Layout& layout){
        *this={};data=layout;selected=-1;
        for(unsigned j=0;j<data.room->count;++j){
            const auto& orb=data.orbs[data.room->first+j];
            targets[j].phase=orb.offset;
            targets[j].place(data.points,data.rails[orb.route]);
        }
    }
    void board(int i,float x,float y){
        if(phase!=Walk||unsigned(i)>=4)return;
        selected=i;
        launch={x,y};
        phase=Enter;
        age=0;
        wheel=i<2?(i?14:30):(i==2?-14:-30);
    }
    void shoot(){
        if(phase!=Aim)return;
        auto u=direction();
        player={cannon(selected)+u.x*14,axis+u.y*14};
        velocity={u.x*6.15f,u.y*6.15f};
        phase=Fire;age=0;
    }
    unsigned collect(){
        unsigned earned=0;
        if(phase!=Fire)return 0;
        for(unsigned i=0;i<data.room->count;++i){
            auto& b=targets[i];
            float dx=b.center.x-player.x,dy=b.center.y-player.y;
            if(b.popped||dx*dx+dy*dy>radius*radius*1.85f)continue;
            b.popped=1;
            earned+=data.orbs[data.room->first+i].value;
            ++hitCount;
        }
        score+=earned;
        return earned;
    }
    unsigned step(int turn,bool fire){
        ++age;++elapsed;
        for(unsigned j=0;j<data.room->count;++j)
            targets[j].advance(data,data.orbs[data.room->first+j]);
        if(phase==Walk)return 0;
        if(phase==Enter){
            float t=age/22.f;
            player={launch.x+(cannon(selected)-launch.x)*t,launch.y+(axis-launch.y)*t-120*t*(1-t)};
            if(age>=22){phase=Aim;age=0;}
        }else if(phase==Aim){
            wheel+=turn;
            if(wheel>70)wheel=70;
            if(wheel<-70)wheel=-70;
            if(fire&&age>=4)shoot();
        }else if(phase==Fire){
            player.x+=velocity.x;player.y+=velocity.y;
            unsigned n=collect();
            if(player.y<247||player.x<558||player.x>882||age>=98){
                phase=Land;age=0;
                if(player.x<573)player.x=573;
                if(player.x>867)player.x=867;
                velocity={0,-1.f};
            }
            return n;
        }else if(phase==Land){
            velocity.y+=.24f;
            if(velocity.y>4.25f)velocity.y=4.25f;
            player.y+=velocity.y;
            if(player.y>=floor-8){
                player.y=floor-8;
                phase=Finish;age=0;
                done=true;
            }
        }
        return 0;
    }
};
}
