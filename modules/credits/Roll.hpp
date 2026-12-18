#pragma once
// The counter, name layout, collisions and motion do not depend on the game SDK.
// Coordinates below are in the course plane, with positive y pointing upwards.
namespace roll {
struct Letter {unsigned short row;unsigned char col,glyph,style,mode;};
struct Body {
    float x,y,height,vy;
    bool pound,landed;
    float previousY;
};
inline unsigned pick(unsigned a){
    a^=a>>16;a*=0x7feb352du;a^=a>>15;a*=0x846ca68bu;return a^(a>>16);
}
inline int contents(unsigned seed,int mode){
    if(mode==1)return 15;
    if(mode==2)return 0;
    unsigned n=pick(seed)%100;
    return n<3?15:n<24?1:0;
}
struct Cell {
    unsigned char left;
    unsigned char shake;
    bool open()const{return left==255;}
    void pop(){left=255;}
    int hit(){
        if(shake||open())return -1;
        bool coin=left!=0;
        if(!coin||!--left)pop();
        shake=9;
        return int(coin);
    }
};
struct Impact {
    int index;
    int coins;
    int direction;
    float x,y;
};
struct Particle {
    float x,y;
    unsigned char age,kind;
};
struct Avatar {
    int stand;
    int drop;
    void reset(){stand=-1;drop=0;}
};
template<int N> struct Timeline {
    const Letter* stream;
    Cell cells[N];
    unsigned frames,duration,rows;
    int begin,end;
    int total;
    Particle bursts[16];
    unsigned index;
    void start(const Letter (&data)[N],int ticks,int lines,unsigned seed){
        stream=data;duration=ticks;rows=lines;frames=total=begin=end=index=0;
        for(auto& q:bursts)q={};
        for(int i=0;i<N;++i)cells[i]={(unsigned char)contents(seed+i,stream[i].mode),0};
    }
    static constexpr float spacing=13.5f;
    static constexpr float floor=-512.f,high=-310.f;
    float x(int i)const{return 456.f+(float(stream[i].col)-15.f)*spacing;}
    float step()const{return (float(rows)*30.f+220.f)/duration;}
    float y(int i)const{return floor-7.f+step()*frames-30.f*float(stream[i].row);}
    void tick(){
        ++frames;
        while(begin<N&&y(begin)>high+36)++begin;
        while(end<N&&y(end)>floor-8)++end;
        for(int i=begin;i<end;++i)if(cells[i].shake)--cells[i].shake;
        for(auto& p:bursts)if(p.age&&++p.age>26)p.age=0;
    }
    Impact strike(int i,int d){
        if(i<0||i>=N||cells[i].open())return {-1,0,0,0,0};
        int coins=cells[i].hit();
        if(coins<0)return {-1,0,0,0,0};
        total+=coins;
        bursts[index++&15]={x(i),y(i),1,(unsigned char)coins};
        return {i,coins,d,x(i),y(i)};
    }
    Impact interact(Body& p,Avatar& a){
        if(a.drop){--a.drop;return {-1,0,0,0,0};}
        int hit=-1,d=0;
        float closest=9999;
        int riding=a.stand;
        a.stand=-1;
        p.landed=false;
        float speed=step();
        if(p.y>high-18){
            a.drop=22;
            if(p.vy>0)p.vy=-.8f;
            return {-1,0,0,0,0};
        }
        for(int i=begin;i<end;++i){
            if(cells[i].open())continue;
            float cx=x(i),cy=y(i),dx=cx-p.x;
            if(dx<=-11.9f||dx>=11.9f)continue;
            float bottom=cy-6.6f,top=cy+6.6f;
            float diff=dx<0?-dx:dx;
            if(cy<floor-6.6f||diff>=closest)continue;
            if(p.vy>speed&&p.previousY+p.height<=bottom-speed+2.f&&p.y+p.height>=bottom){
                hit=i;d=-1;closest=diff;
            }else if(p.vy<=speed&&p.y<=top+1.5f&&
                    (p.previousY>=top-speed-2.f||riding==i)){
                hit=i;d=1;closest=diff;
            }
        }
        if(d<0){
            p.y=y(hit)-6.8f-p.height;
            p.vy=-.7f;
            return strike(hit,d);
        }
        if(d>0){
            if(p.pound){
                Impact v=strike(hit,d);
                if(cells[hit].open())return v;
                p.vy=2.f;p.y=y(hit)+7.f;
                return v;
            }
            a.stand=hit;p.landed=true;
            p.y=y(hit)+6.6f;p.vy=0;
        }
        return {-1,0,0,0,0};
    }
};
}
