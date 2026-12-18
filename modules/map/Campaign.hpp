#pragma once
#include "sys/Svc.h"
#include "sys/Save.h"
#if TWIN_CINEMA || TWIN_LANDSCAPES || TWIN_AVATARS || TWIN_MAP_ACTION_DETAIL || TWIN_PANELS || TWIN_BLAST || TWIN_CREDITS
#include "sys/File.h"
#include "sys/Allocator.h"
extern "C" u32 nngxGetPhysicalAddr(const void*);
#endif
#if TWIN_CINEMA
#include "MovieStream.hpp"
#endif
#if TWIN_CAMERA
#include "Lens.hpp"
#endif
#if TWIN_MUSIC
namespace wii_music {
static inline void houseResult(bool won);
static inline void starCoins(bool all);
static inline void ensureMapSong(unsigned world);
}
#endif

namespace campaign {
#include "Options.hpp"
template<class T> static T& mem(u32 a) {return *reinterpret_cast<T*>(a);}
template<class T> static T& at(void* p,int d) {return *reinterpret_cast<T*>(static_cast<u8*>(p)+d);}
static void trace(const char* msg,u32 a=0,u32 b=0,u32 c=0,u32 d=0) {
#ifdef TWIN_DEBUG
    static struct Line {u32 tag,i;char msg[24];u32 a,b,c,d;} notes[96];
    static unsigned counter;
    auto& row=notes[counter%96];
    row.tag=0x57474f4c;
    row.i=++counter;
    unsigned p=0;while(msg[p]&&p<23){row.msg[p]=msg[p];++p;}
    row.msg[p]=0;
    row.a=a;row.b=b;row.c=c;row.d=d;
    asm volatile(""::"r"(&row):"memory");
    char line[98]={'W','X','G',' '};
    unsigned i=4;
    while(*msg&&i<57) line[i++]=*msg++;
    const u32 args[]={a,b,c,d};
    for(u32 x:args){
        line[i++]=' ';
        for(int j=28;j>=0;j-=4) line[i++]="0123456789abcdef"[(x>>j)&15];
    }
    line[i++]='\n';
    svcOutputDebugString(line,i);
#else
    (void)msg;(void)a;(void)b;(void)c;(void)d;
#endif
}

struct Pad {
    u32 hold,hit;
    bool tap;
    int x,y;
};
static u8* controller(){
    auto* m=mem<u8*>(0x5f3b38);
    if(!m||!at<u32>(m,0xd0)||!at<u8**>(m,0xd8))return nullptr;
    return *at<u8**>(m,0xd8);
}
static Pad poll(){
    static u32 prev;
    static bool down;
    auto* pad=controller();
    u32 held=pad?at<u32>(pad,0x110):0;
#if TWIN_CAMERA
    // Gold folds both menu keys into Start. The controller manager still
    // exposes the physical HID mask, so Select can frame the full map.
    auto* m=mem<u8*>(0x5f3b38);
    if(pad&&m&&(at<u32>(m,0x11c)&12u)==4u)held=(held&~2048u)|4096u;
#endif
    u32 trig=held&~prev;
    prev=held;
    volatile u8* pen=(volatile u8*)0x006a355c;
    bool touching=pen[0]!=0;
    bool tap=touching&&!down;
    down=touching;
    return {held,trig,tap,*reinterpret_cast<volatile s16*>(pen+10),*reinterpret_cast<volatile s16*>(pen+12)};
}
enum Key:u32 {A=1,B=2,X=8,Y=16,Start=2048,Select=4096,L=8192,R=16384,Up=0x110000,Down=0x220000,Left=0x440000,Right=0x880000};

static bool wii;
static u8 profile,world=1,stage=1;
static int stageWorld();
static unsigned levelKey(){return wii?(unsigned(stageWorld())<<8|stage):0;}
static GameState* state(){return mem<GameState*>(0x005ed308);}

#if TWIN_CINEMA
namespace movie {
enum Reel:unsigned {None=0,Intro,Rescue,Staff,After};
static void prepare(Reel id=Intro);
}
#endif
#include "Progress.hpp"
#if TWIN_CREDITS
#include "Staff.hpp"
#endif
#if TWIN_COIN_HUNT
#include "CoinHunt.hpp"
#endif
static int stageWorld(){
#if TWIN_CREDITS
    if(stage==staff::course)return 1;
#endif
#if TWIN_COIN_HUNT
    if(stage==hunt::file)return hunt::choice.world();
#endif
    return world;
}
static bool anyItem(){return !(wii&&((stage>=26&&stage<=29)||stage==42))&&TWIN_PICKER&&!((journal.noItems>>(wii?1:0))&1);}
static bool front,original,locked,pressed;
static int cursor;

#include "CompactGlyph.hpp"
struct Panes {
    m2d::EmbedLayoutBase_c* l;
    bool dirty;
#if TWIN_CAMERA
    float scale=1,left=0,top=0;
#if TWIN_GRASSLAND
    float aspect=1;
#endif
#endif
    void begin(){
        if(!dirty){dynamicgfx::finishDraws();dirty=l->isCmdListDirty=true;}
    }
    void show(nw::lyt::Pane* p,bool v) {
        if(p&&bool(p->flag&1)!=v) {
            begin();p->flag=(p->flag&~1u)|unsigned(v);
        }
    }
    void show(const char* name,bool v){show(l->getPane(name),v);}
    nw::lyt::Pane* numbered(const char* name,int n){
        char buf[17];int i=0;
        while(*name&&i<13)buf[i++]=*name++;
        if(n>=10)buf[i++]='0'+n/10;
        buf[i++]='0'+n%10;buf[i]=0;
        return l->getPane(buf);
    }
    void move(nw::lyt::Pane* b,int x,int y,int w,int h) {
        if(!b)return;
        float width=w,height=h,cx=x+.5f*w,cy=y+.5f*h;
#if TWIN_CAMERA
        if(scale!=1){
            cx=(cx-left)*scale;cy=(cy-top)*scale;
            width*=scale;height*=scale;
#if TWIN_GRASSLAND
            cy*=aspect;height*=aspect;
#endif
        }
#endif
        float sx=cx-l->layout.layoutSize.x*.5f,sy=l->layout.layoutSize.y*.5f-cy;
        if(b->translate.x!=sx||b->translate.y!=sy||b->size.x!=width||b->size.y!=height){
            begin();b->translate.x=sx;b->translate.y=sy;b->size.x=width;b->size.y=height;
        }
        show(b,true);
    }
    void blit(nw::lyt::Pane* b,int x,int y,int u,int v,int w,int h,int dw=0,int dh=0,int texW=256,int texH=0) {
        if(!texH)texH=l->layout.layoutSize.x==320.f?128:compact_glyph::rebase(u,v);
        if(!b)return;
        move(b,x,y,dw?dw:w,dh?dh:h);
        auto* img=static_cast<nw::lyt::Picture*>(b);
        auto* q=at<float*>(img,0x150);
        if(!q||!img->texCoordAry[0]||!img->texCoordAry[1])return;
        float x0=float(u)/texW,x1=float(u+w)/texW,y0=float(v)/texH,y1=float(v+h)/texH;
        if(q[0]==x0&&q[1]==y0&&q[2]==x1&&q[5]==y1)return;
        begin();
        q[0]=q[4]=x0;q[2]=q[6]=x1;q[1]=q[3]=y0;q[5]=q[7]=y1;
        img->isTexCoordInited=false;
    }
    void tile(nw::lyt::Pane* b,int x,int y,int u,int v,int w,int h) {
        blit(b,x,y,u,v,w,h,w,h,512,256);
    }
    void text(const char* name,const wchar_t* buf){
        auto* t=static_cast<nw::lyt::TextBox*>(l->getPane(name));
        if(!t||!t->textBuf)return;
        int i=0;while(buf[i]&&buf[i]==t->textBuf[i])++i;
        if(buf[i]==t->textBuf[i])return;
        int n=0;while(buf[n])++n;
        if((n+1)*2>t->textBufBytes)return;
        begin();t->SetString(buf);
    }
};
#if TWIN_CINEMA
#include "Movie.hpp"
#endif
#if TWIN_LANDSCAPES
#include "Landscape.hpp"
#endif
#include "World.hpp"
static void layout(m2d::EmbedLayoutBase_c* l) {
    Panes p{l,false};
    if(wii){
        if(ScCourseSelect::instance)mapLayout(p);
        else numbers(p);
    }
    if(l->layout.layoutSize.x==320.f){
        auto* root=l->getPane("TwinMenu");
        if(root){
            bool on=!original;
            p.show(root,on);
            bool option=on&&TWIN_PICKER;
            p.show("TOn0",option&&!(journal.noItems&1));p.show("TOff0",option&&(journal.noItems&1));
            p.show("TOn1",option&&!(journal.noItems&2));p.show("TOff1",option&&(journal.noItems&2));
            p.show("TCur0",on&&cursor==0);p.show("TCur1",on&&cursor==1);
            p.show("TCurR0",on&&cursor==0);p.show("TCurR1",on&&cursor==1);
            p.show("TErr",on&&sdError);
        }else if(auto* badge=l->getPane("TFile3DS")){
            // Leave enough space for native longer copy/erase prompts.
            bool room=true;
            for(int i=0;i<2;i++){
                const char* key=i?"T_Message_01":"T_Message_00";
                auto* t=static_cast<nw::lyt::TextBox*>(l->getPane(key));
                if(t&&t->parent&&t->parent->alpha&&t->textBuf){
                    int n=0;
                    while(n<17&&2*n<t->textBufBytes&&t->textBuf[n])++n;
                    if(n>16)room=false;
                }
            }
            p.show(badge,room&&!wii);p.show("TFileWii",room&&wii);
        }
    }
}

mw_bl(0x0024ac44)
void readyTitle(void* menu){
    releaseMapTextures();
#if TWIN_CINEMA
    movie::close();movie::release();movie::resetSeries();
#endif
#if TWIN_CREDITS
    staff::active=false;
#endif
    if(wii)leaveWii();
    front=original=pressed=locked=false;
    warp=returning=false;
    activeWorld=nextRegion=enterDelay=errorTimer=ripple=checkpointWorld=checkpointStage=0;
    world=stage=1;
    reinterpret_cast<void(*)(void*)>(0x36238c)(menu);
}
mw_bl(0x00362c90)
void numberState(void* stateMgr) {
    if(!locked) reinterpret_cast<void(*)(void*)>(0x38b438)(stateMgr);
}
mw_bl(0x00371ff8)
void frontTick(void* menu){
    if(wii&&!front) leaveWii();
    Pad pad=poll();
    static bool toMenu;
    if(!front) {
        front=true;original=false;toMenu=false;
        openJournal();
        trace("Welcome",(u32)menu,(u32)controller(),(u32)SaveMgr::sInstance,(u32)state());
    }
    if(pad.hit||pad.tap)trace("key",pad.hit,pad.x,pad.y,at<u32>(controller(),4));
    // The native Options button occupies the same pixels as the footer.
    // Do not give it the touch that dismissed this screen.
    if(toMenu&&!mem<u8>(0x6a355c)){toMenu=false;original=true;}
    if(pressed||toMenu){}else if(original){
        if(pad.hit&X)original=false;
    }else{
        if(pad.hit&B)original=true;
        if(pad.hit&(Down|Up|Left|Right))cursor^=1;
        bool toggle=(pad.hit&X)!=0;
        bool choose=(pad.hit&(A|Start))!=0;
        if(pad.tap){
            if(pad.y>=43&&pad.y<189) {
                cursor=pad.y>=116?1:0;
                toggle=TWIN_PICKER&&pad.x>=205;
                choose=!toggle;
            }else if(pad.y>=196){
                // Footer buttons share the same commands as their physical keys.
                constexpr bool any=TWIN_PICKER;
                if(pad.x<(any?113:160))toMenu=true;
                else if(any&&pad.x<224)toggle=true;
                else choose=true;
            }
        }
        if(toggle&&TWIN_PICKER) {
            journal.noItems^=1u<<cursor;
            commit();
        }
        if(choose) {
            if(!cursor||enterWii())pressed=true;
        }
    }
    locked=!original&&!pressed;
    auto* p=controller();
    u32 a=at<u32>(p,4),b=at<u32>(p,0x110);
    u8 pen=mem<u8>(0x6a355c);
    if(pressed||locked)mem<u8>(0x6a355c)=0;
    if(pressed)at<u32>(p,4)=at<u32>(p,0x110)=1;
    reinterpret_cast<void(*)(void*)>(0x362e94)(menu);
    at<u32>(p,4)=a;at<u32>(p,0x110)=b;mem<u8>(0x6a355c)=pen;
    locked=false;
}
mw_bl(0x00372000)
int frontChoice(void* menu){
    int i=(original||pressed)?reinterpret_cast<int(*)(void*)>(0x36286c)(menu):-1;
    if(pressed&&i>=0)i=0;
    if(i>=0) {
        trace("campaign",wii,cursor,i,journal.noItems);
        front=pressed=false;
    }
    return i;
}
mw_bl(0x00200e44)
void courseName(void* dst,int mode,int w,int l) {
    reinterpret_cast<void(*)(void*,int,int,int)>(0x1cebd8)(dst,mode,w,l);
    if(wii&&returning) {
        // This runs during the black transition. A GPU wait here can
        // strand a physical 3DS with only the map song still running.
        // Retire map textures on re-entry or at the title instead.
        char* s=at<char*>(dst,4);
        bool alternate=world==3&&(stage==4||stage==5)&&redOn();
#if TWIN_SKY_GATE
        if(world==7&&stage==Castle&&focus==25)alternate=true;
#endif
        s[0]=alternate?'X':'W';
#if TWIN_FRIENDS
        if(friends::visit.key==levelKey()&&!friends::visit.rewardRoom)
            s[0]=alternate?'H':'F';
#endif
        s[1]='0';s[2]='0'+stageWorld();s[3]='-';
        s[4]='0'+stage/10;s[5]='0'+stage%10;s[6]=0;
    }
    trace("course",levelKey(),mode,w,l);
}
}
