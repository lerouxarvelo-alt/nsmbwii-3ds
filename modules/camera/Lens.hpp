#pragma once
// Camera coordinates remain in the route projection. Apply this transform
// only to the landscape, route events and actors, leaving the HUD at 1:1.
namespace framing {
inline float clamp(float a,float lo,float hi){return a<lo?lo:a>hi?hi:a;}
inline float follow(float a,float b,float speed){
    float d=b-a;
    return d<.125f&&d>-.125f?b:a+d*speed;
}
struct Lens {
    float x,y,zoom;
    int region;
    unsigned tick;
    int ax,ay;
    void reset(){*this={};}
    void aim(int px,int py){ax=px;ay=py;}
#if TWIN_GRASSLAND
    // Measured from the 836 by 456 reference. A 240-unit course span is
    // 174.6 source pixels wide. Use all 240 rows of the handheld display.
    static constexpr float islandZoom=1.16025f;
    static constexpr float islandHeight=1.3f;
    static constexpr float firstCenter=284.f,lastCenter=848.f;
    static constexpr float islandTop=52.f;
    static constexpr float towerTop=40.f;
    static constexpr float flagTop=11.f;
    static float center(float at){return clamp(at,firstCenter,lastCenter);}
    static float soft(float t){
        t=clamp(t,0,1);
        return t*t*(3-2*t);
    }
    // SELECT temporarily moves the camera without changing the stop, route,
    // progress or the position used for enemy encounters. Wii pans by ten
    // field units per tick, or three units in this 1024-wide projection.
    static constexpr float west=251.f;
    static constexpr float low=256.f-240.f/islandHeight;
    static constexpr unsigned duration=28;
    struct Pan {
        bool held;
        unsigned restore;
        float cx,top;
    } pan;
    bool surveying()const{return pan.held;}
    bool detached()const{return surveying()||pan.restore;}
    float panCenter()const{
        if(pan.held)return pan.cx;
        return pan.cx+(center(float(ax))-pan.cx)*soft(float(pan.restore)/duration);
    }
    bool examine(bool select,int dx,int dy,bool interrupt){
        if(select&&region==1&&zoom>0){
            if(!pan.held){
                pan={true,0,x+200.f/zoom,y};
            }
            pan.cx=clamp(pan.cx+3.f*dx,west,lastCenter);
            pan.top=clamp(pan.top+float(dy)*2.f,0.f,low);
            return true;
        }
        if(!detached())return false;
        pan.held=false;
        if(interrupt||++pan.restore>=duration){
            pan={};
            // Snap back before processing the next command, including an
            // immediate level entry or a second look in the opposite direction.
            region=0;
            return false;
        }
        return true;
    }
    void meadow(bool first,int entry,bool inspecting,int stop,unsigned raised){
        float mid=center(float(ax));
        float upper=islandTop;
        // Do not track every change in the path height. Move only to
        // reveal a hoisted flag or make room for the course jump.
        if(raised&1){
            float tower=soft((mid-282.f)/88.f)*soft((679.f-mid)/97.f);
            upper+=(towerTop-upper)*tower;
        }
        if(raised&2)upper+=(flagTop-upper)*soft((mid-637.f)/95.f);
        if(detached()){
            const float t=pan.held?0.f:soft(float(pan.restore)/duration);
            zoom=islandZoom;
            x=panCenter()-200.f/zoom;
            y=clamp(pan.top+(upper-pan.top)*t,0,low);
            return;
        }
        float target=islandZoom;
        if(!inspecting&&entry>0&&stop!=24&&stop!=22){
            float u=soft((18-entry)/18.f);
            target+=.16f*u;
            mid+=(float(ax)-mid)*u;
            upper+=clamp(float(ay)-upper-110,-43,33)*u;
        }
        if(first)zoom=target;
        else zoom=follow(zoom,target,entry?.19f:.112f);
        float left=clamp(mid-200.f/zoom,0,1024.f-400.f/zoom);
        if(first||left-x>153||x-left>153){x=left;y=upper;}
        else{
            x=follow(x,left,.25f);
            y=follow(y,upper,.175f);
        }
        x=clamp(x,0,1024.f-400.f/zoom);
        y=clamp(y,0,256.f-240.f/(zoom*islandHeight/islandZoom));
    }
#endif
    void update(unsigned clock,int world,int width,int height,bool walking,int look,
                bool transition,bool inspecting,int entry,int stop=0,unsigned raised=3){
        if(clock==tick&&region==world)return;
        bool first=region!=world||!region||clock<tick;
        tick=clock;region=world;
#if TWIN_GRASSLAND
        if(world==1){meadow(first,entry,inspecting,stop,raised);return;}
        pan={};
#else
        (void)raised;
#endif
        static constexpr float base[]={1.61f,1.235f,1.61f,1.62f,1.92f,1.65f,1.75f,1.70f,1.57f,1.24f};
        float target=base[world];
        float feet=149.f;
        // A centered camera cut off the roof of the final castle. Move the
        // player toward the lower third and leave space for the flag track.
        const bool fortress=stop==24||(stop==25&&world==7);
        const bool keep=fortress&&world==8;
        // World 1's long straight has room for the skyline. Keep a stable
        // focal length when setting off and avoid chasing a short Y detour.
        if(world==1&&!inspecting){
            // The W1 flagpole reaches 118 projection units above the node.
            feet=fortress ? 181.f : 149.f;
        }
        else if(inspecting){target=1.05f;if(keep)feet=204.f;}
        else if(transition)target=1.27f;
        else if(walking)target-=.13f;
        else if(keep){target=1.035f;feet=204.f;}
        else if(fortress){target=clamp(target,1.20f,1.51f);feet=182.f;}
        else if(stop==22){target=clamp(target,1.20f,1.57f);feet=169.f;}
        if(entry>0&&!inspecting&&!(world==1&&fortress))target+=(19-entry)*(keep?.003f:fortress?.008f:.012f);
        if(first)zoom=target;
        else zoom=follow(zoom,target,entry?.19f:.069f);
        // Redirect attention to an upcoming bend. Each map has room for a
        // little more sky above the path and a short foreground below it.
        float px=ax,py=ay;
        if(world==1&&!inspecting){
            float q=py-169.f;
            py=169.f+q*(q<0?.40f:.60f);
        }
        if(walking&&!transition)px+=look*18.f/zoom;
        float left=clamp(px-200.f/zoom,0,width-400.f/zoom);
        float top=clamp(py-feet/zoom,0,height-240.f/zoom);
        if(first||left-x>153||x-left>153||top-y>102||y-top>102){x=left;y=top;}
        else{
            x=follow(x,left,walking?.21f:.155f);
            y=follow(y,top,walking?.21f:.155f);
        }
        x=clamp(x,0,width-400.f/zoom);
        y=clamp(y,0,height-240.f/zoom);
    }
};
static Lens lens;
}
