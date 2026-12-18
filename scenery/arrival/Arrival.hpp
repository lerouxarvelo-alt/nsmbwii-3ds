#pragma once
// Opening choreography measured against the USA Wii map after the birthday
// reel. Frame zero is the iris over the grass, not the start of the movie.
namespace arrival {
struct View { float center, top; };
struct Actor {
    int x,y,index;
    bool visible;
};
struct Hero {
    int x,y,dir;
    bool visible,walk;
    float scale;
};
static float linear(unsigned f,unsigned a,unsigned b){
    return f<=a?0.f:f>=b?1.f:float(f-a)/float(b-a);
}
static float ease(unsigned f,unsigned a,unsigned b){
    const float u=linear(f,a,b);
    return u*u*(3.f-2.f*u);
}
static int pixel(float x){return int(x+(x<0?-.5f:.5f));}
struct Sequence {
    // Only this map visit can be pending. Never write a cinematic flag into
    // the player's record or use a save counter that could alias other events.
    unsigned age,skip,prompt;
    bool pending,live,ready;
    template<class Record>
    void select(const Record& r,int slot){
        *this={};
        if(slot<0||slot>=3||r.active)return;
        for(auto& row:r.flags)for(auto bits:row)if(bits)return;
        pending=true;
    }
    void begin(int region,int node,bool movie){
        live=false;age=skip=prompt=0;ready=false;
        if(movie)return;
        live=pending&&region==1&&node==1;
        pending=false;
    }
    bool advance(unsigned clock,bool pressed,bool held){
        if(!live)return false;
        // Require a neutral input sample on this map after the iris. Holding
        // A from the film, or holding through file select, cannot skip twice.
        if(skip)++skip;
        else if(ready&&pressed&&age<725)skip=1;
        else ++age;
        if(!held&&!pressed)ready=true;
        if(skip>=40||age>=765){
            live=false;
            prompt=clock;
        }
        return true;
    }
    View camera()const{
        // Keep the tower's landing platform near y=77 on a 240-line screen.
        const float fly=ease(age,41,150);
        const float back=ease(age,616,698);
        const float step=ease(age,728,762);
#if TWIN_GRASSLAND
        float center=251.f+225.f*(fly-back)+33.f*step;
        float top=52.f-20.f*(fly-back);
        float cut=ease(skip,1,40);
        return {center+(284.f-center)*cut,top+(52.f-top)*cut};
#else
        float center=241.f+235.f*fly-242.f*back+8.f*step;
        float top=48.35f-23.f*(fly-back);
        float cut=ease(skip,1,40);
        return {center+(242.f-center)*cut,top+(48.35f-top)*cut};
#endif
    }
    Hero player()const{
        // The real route bends at K011, pauses on W1S0 and proceeds to
        // W101 for the 3DS A-to-enter shortcut. No fake save or Trip state.
        unsigned t=age;
        if(skip){
            unsigned start=age<635?635:age;
            t=start+unsigned((765-start)*linear(skip,1,40));
        }
        float a=linear(t,642,660),b=linear(t,660,701),c=linear(t,727,759);
        float grow=ease(t,642,649);
#if TWIN_GRASSLAND
        int x=141+pixel(47.f*b+54.f*c);
#else
        int x=134+pixel(54.f*(b+c));
#endif
        return {x,141+pixel(28.f*a),a<1.f?0:1,
                grow>.04f,(t<701||(t>=727&&t<759)),grow};
    }
    int title()const{
        return age<672&&skip<17?22:player().x<232?0:1;
    }
    Actor ship()const{
        if(!live||age>478)return {};
        // Travel toward the center of the fortress pan, brake to hover
        // four tile widths beside Larry's landing spot, then climb away.
        float f=float(age);
        float x=age<124?179.f+1.75f*f:396.f+44.f*(1.f-(1.f-linear(age,124,174))*(1.f-linear(age,124,174)));
        float y=107.f-49.f*ease(age,28,158);
        unsigned phase=(age+50)%240;
        float bob=3.f*ease(phase<=120?phase:240-phase,0,120);
        float sail=age>299?float(age-299):0.f;
        x+=.00845f*sail*sail;y-=.00174f*sail*sail;
        x+=float(skip*skip)*.53f;
        y-=float(skip*skip)*.14f;
        return {pixel(x),pixel(y-bob),int((age/5)%3),true};
    }
    Actor larry(bool cleared,unsigned clock)const{
        if(cleared)return {};
        if(live&&age<219)return {};
        unsigned tick=live?age+skip:clock;
        if(live&&tick<271){
            const float f=linear(tick,219,271);
            // Feet at ship deck, then at the center of the turret.
            const int pose=tick<228?0:tick<246?1:2;
            return {pixel(434.f+42.f*f),pixel(54.f+34.f*f-211.f*f*(1-f)),pose,true};
        }
        if(live&&tick<288)return {476,88,tick<278?3:4,true};
        return {476,88,5+int((tick%50)*3/50),true};
    }
};
static Sequence state;

// This is the World 1 map actor, separate from the boss in the course.
// The return visit already has an exit saved. Hold only the route presentation.
struct TowerChase {
    enum : unsigned {
        emerge=15, land=16, readyJump=15, flight=60,
        first=emerge+land+readyJump, second=first+flight+land,
        third=second+flight+land, inside=third+flight,
        panBack=inside+60, end=panBack+72, cutLength=40
    };
    unsigned age,cut;
    bool live,ready;
    void begin(int region,bool tower,unsigned before,unsigned after,bool castleDone){
        *this={};
        live=region==1&&tower&&!(before&3u)&&(after&1u)&&!castleDone;
    }
    bool advance(bool pressed,bool held){
        if(!live)return false;
        if(cut)++cut;
        else if(ready&&pressed&&age<end-cutLength)cut=1;
        else ++age;
        if(!held&&!pressed)ready=true;
        if(cut>=cutLength||age>=end)live=false;
        return true;
    }
    View camera()const{
        // Pan to the castle while the boss crosses W104 and W106. Keep
        // the first apex on screen, then restore the ordinary tower lens.
#if TWIN_GRASSLAND
        const float home=40.f,right=848.f;
#else
        const float home=158.2f-149.f/1.235f;
        const float right=1024.f-200.f/1.235f;
#endif
        float back=ease(age,panBack,end);
        float keep=1.f-ease(cut,1,cutLength);
        return {476.f+(right-476.f)*(ease(age,first-10,third+30)-back)*keep,
                home-(home-10.f)*(ease(age,0,first)-back)*keep};
    }
    struct Spot {float x,y,z;};
    struct Frame {Actor actor;float size;};
    // World 1 projection (28.5 degrees) in the route's 1024 x 256 plane.
    static Frame project(Spot p,int cell,float size=1.f){
        float depth=1.f-(.8788171f*p.z+.4771588f*p.y)/1850.f;
        int x=pixel(188.f+.3f*p.x);
        int y=pixel(169.f+(.4771588f*p.z-.8788171f*p.y)*.3f/depth);
        return {{x,y,cell,true},size};
    }
    static Frame hop(Spot a,Spot b,unsigned t,bool last){
        // Wii updates vy before integrating each frame. Snap to the
        // route marker on descent. Larry's map parameters are 60 and 15.
        const float dt=float(t), u=dt/flight;
        const float g=2.f*(b.y-a.y-15.f*flight)/(flight*flight);
        Spot p={a.x+(b.x-a.x)*u,a.y+15.f*dt+.5f*g*dt*(dt+1.f),a.z+(b.z-a.z)*u};
        if(t>=flight||((15.f+g*dt)<0.f&&p.y<=b.y))
            return last?Frame{}:project(b,t<flight+7?3:4);
        // The castle takes him in during the last 100 map units.
        float size=1.f;
        if(last&&t>flight-10)size-=.6f*ease(t,flight-10,flight);
        return project(p,t<14?0:t<34?1:2,size);
    }
    // The unbeaten tower also takes Larry inside when the player enters.
    static Frame entry(unsigned t){
        if(t>=emerge)return {};
        Spot p={960.f,225.f,-157.58f};
        p.y+=5.f*t-175.f*t*(t+1.f)/(emerge*emerge);
        return project(p,t<4?0:t<8?1:2,1.f-ease(t,4,emerge));
    }
    Frame pose()const{
        if(!live||age>=inside||cut>=8||!age)return {};
        // cobToride/Koopa, RouteInfo demo1, demo2, cobCastle + (0,100,50).
        constexpr Spot roof={960.f,225.f,-157.58f};
        constexpr Spot four={1380.f,0.f,0.f},six={2100.f,1.5f,0.f};
        constexpr Spot gate={2340.f,176.5f,-220.f};
        Frame f;
        if(age<emerge){
            float t=float(age);
            Spot p=roof;p.y+=-100.f+10.f*t-50.f*t*(t+1.f)/(emerge*emerge);
            f=project(p,age<9?0:1,ease(age,0,emerge));
        }else if(age<first){
            int pose=age<emerge+7?3:age<emerge+land?4:age<first-6?5:3;
            f=project(roof,pose);
        }else if(age<second)f=hop(roof,four,age-first,false);
        else if(age<third)f=hop(four,six,age-second,false);
        else f=hop(six,gate,age-third,true);
        if(cut)f.size*=1.f-ease(cut,1,8);
        return f;
    }
};
static TowerChase chase;
}
