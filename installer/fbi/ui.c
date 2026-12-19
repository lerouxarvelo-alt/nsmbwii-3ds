/* Original low-resolution interface. The same renderer draws the HOME art. */
#include "ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

typedef uint32_t Color;
#define WHITE 0xffffff
#define INK 0x102d55
#define BLUE 0x085caa
#define TURQ 0x0091c7
#define YELLOW 0xffdb43
#define DARK 0x0a2950
#define RED 0xc53939
#define GREEN 0x087950

static int w, h;
static uint8_t *pixels;
static void canvas(uint8_t *p, int width, int height) {
    pixels = p; w = width; h = height;
}
static void box(int x, int y, int a, int b, Color c) {
    int right = x+a, bottom = y+b;
    if (right > w) right = w;
    if (bottom > h) bottom = h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (bottom <= y) return;
    for (; x < right; ++x) {
        uint8_t *out = pixels + (x*h + h-bottom)*3;
        for (int j=y; j<bottom; ++j) {
            *out++ = c; *out++ = c>>8; *out++ = c>>16;
        }
    }
}
static Color blend(Color a, Color b, unsigned n, unsigned d) {
    Color c = 0;
    for (int s=0; s<=16; s+=8)
        c |= (((a>>s & 255)*(d-n)+(b>>s & 255)*n)/d)<<s;
    return c;
}
static void disk(int x, int y, int r, Color c) {
    for (int i=-r; i<=r; ++i) {
        int a = (int)sqrtf((float)(r*r-i*i));
        box(x-a, y+i, 2*a+1, 1, c);
    }
}
static void roundbox(int x,int y,int a,int b,int r,Color c) {
    box(x+r,y,a-2*r,b,c); box(x,y+r,a,b-2*r,c);
    for(int k=0; k<4; ++k)
        disk(x+((k&1)?a-r-1:r),y+((k&2)?b-r-1:r),r,c);
}

static const uint8_t font[][7] = {
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14},
    {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},
    {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
    {15,16,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
    {7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17},{17,25,25,21,19,19,17},{14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
    {0,0,0,0,0,6,6},{0,0,0,14,0,0,0},{1,1,2,4,8,16,16},{8,4,2,1,2,4,8},
    {0,10,10,0,10,10,0},{0,4,4,31,4,4,0},{17,2,2,4,8,8,17},{0},
    {0,0,14,1,15,17,15},{16,16,30,17,17,17,30},{0,0,15,16,16,16,15},
    {1,1,15,17,17,17,15},{0,0,14,17,31,16,14},{6,8,8,30,8,8,8},
    {0,15,17,17,15,1,14},{16,16,30,17,17,17,17},{4,0,12,4,4,4,14},
    {2,0,6,2,2,18,12},{16,16,18,20,24,20,18},{12,4,4,4,4,4,14},
    {0,0,26,21,21,21,21},{0,0,30,17,17,17,17},{0,0,14,17,17,17,14},
    {0,30,17,17,30,16,16},{0,15,17,17,15,1,1},{0,0,22,25,16,16,16},
    {0,0,15,16,14,1,30},{8,8,30,8,8,8,6},{0,0,17,17,17,17,15},
    {0,0,17,17,17,10,4},{0,0,17,17,21,21,10},{0,0,17,10,4,10,17},
    {0,17,17,17,15,1,14},{0,0,31,2,4,8,31}
};
static unsigned glyph(char c) {
    const char *alphabet="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.-/>:+% abcdefghijklmnopqrstuvwxyz";
    const char *f=strchr(alphabet,c);
    return f ? (unsigned)(f-alphabet) : 43;
}
static int advance(char c) {
    if (c==' ' || c=='.') return 4;
    if (c=='l' || c=='i' || c=='I' || c=='1') return 5;
    return 6;
}
static int measure(const char *t, int sz) {
    int n=0; while (*t) n+=advance(*t++);
    return (n-1)*sz;
}
static void words(int x, int y, int sz, const char *t, Color c, int edge) {
    for (; *t; ++t) {
        const uint8_t *rows=font[glyph(*t)];
        int narrow = advance(*t)<6 ? sz : 0;
        for(int j=0; j<7; ++j)
            for (int i=0; i<5; ++i)
                if (rows[j] & (16>>i))
                    box(x+i*sz-edge-narrow,y+j*sz-edge,sz+2*edge,sz+2*edge,c);
        x += advance(*t)*sz;
    }
}
static void center(int y, int sz, const char *t, Color c) {
    words((w-measure(t,sz))/2,y,sz,t,c,0);
}
static void sparkle(int x,int y,int r) {
    for (int i=-r; i<=r; ++i) {
        int d=(r-abs(i))*(r-abs(i))/(r*2);
        box(x-d,y+i,2*d+1,1,0xffdf5e);
    }
    box(x-1,y-r/2,3,r+1,WHITE);
    box(x-r/3,y-1,2*(r/3)+1,3,WHITE);
}
static void cloud(int x,int y,int r) {
    for(int j=1; j>=0; --j) {
        Color c=j?0xafeaf9:WHITE;
        disk(x,y+j*3,r,c); disk(x+r,y+r/3+j*3,r*2/3,c);
        disk(x-r,y+r/3+j*3,r*2/3,c);
        roundbox(x-r*2,y+r/3+j*3,r*4,r,4,c);
    }
}
static void flag(int x, int y, int a, int b) {
    int pole=a/9;
    box(x-pole,y,pole+2,b*3/2,INK); box(x-pole+1,y,pole,b*3/2,0xffde8a);
    disk(x-pole/2,y-1,pole+1,INK); disk(x-pole/2,y-1,pole,YELLOW);
    disk(x-pole/2-1,y-2,pole/2,WHITE);
    for(int i=0;i<a;++i) {
        int rise = (i<a/3 ? -i : i-a*2/3)/5;
        if (i>a*2/3) rise=(a*2/3-i)/5;
        int notch = i>a*3/4 ? (i-a*3/4) : 0;
        int start=y+2+rise+notch;
        int len=b-notch*2;
        box(x+i,start,1,len,0x971433);
        box(x+i,start+1,1,len-4,i<a/2?0xff3440:0xe51c39);
        box(x+i,start+1,1,2,0xff8281);
    }
    /* Keep the white numeral clear of the gold flagpole. */
    int step = (b-4)/7, left=x+a*3/8, top=y+(b-step*7)/2+1;
    box(left-step/2,top,step+1,step*6,WHITE);
    box(left-step*3/2,top+step,step,step,WHITE);
    box(left-step*3/2,top+step*5,3*step+1,step,WHITE);
}
void draw_sky(uint8_t *p, int width, int height) {
    canvas(p,width,height);
    int floor=h-h/7;
    for(int y=0; y<h; ++y)
        box(0,y,w,1,blend(0x0989e7,0xb4f7fe,y,h));
    if(w<=64) {
        box(0,floor,w,h-floor,0x298c54); box(0,floor,w,3,0xb5f22e);
        flag(10,7,34,26);
        sparkle(42,6,4);
        return;
    }
    int big=w>300, sz=big?8:5, crest=big?28:12;
    cloud(w/12,h/6,w/20); cloud(w-w/12,h/8,w/17);
    cloud(w*2/3,h/4,w/40);
    cloud(w/3,h*2/3,w/24);
    for(int k=0; k<7; ++k) {
        int x=w*(k*17-3)/100;
        int a=w/9;
        int y=h*(k%3==0?32:(k%2?58:63))/100;
        Color c=k%3==0?0x4bcbd8:0x55d7ad;
        roundbox(x-a,y,2*a,h,a-1,c);
        roundbox(x-a+4,y+3,2*a-11,h,a-7,k%3==0?0x75e7ec:0x86ebc6);
        disk(x-a/2,y+a/2,a/7,0xc4fff2);
    }
    for (int k=0; k<14; ++k) {
        int x=k*w/13, y=floor-(k*11%13);
        int a=big?22:12;
        disk(x,y,a,0x189568); disk(x,y-5,a-2,0x65d64f);
        disk(x-3,y-8,a-6,0x9de73e);
    }
    box(0,floor,w,h-floor,0xc4762e);
    for(int i=-12; i<w; i+=20) {
        box(i+1,floor+9,18,9,0xf4ac49);
        box(i+11,floor+20,18,9,0xffbe5d);
        box(i+1,floor+31,18,8,0xe69230);
        disk(i+10,floor+3,10,0x895726);
        disk(i+10,floor,10,0x258d44);
        disk(i+10,floor-4,10,0x77d334);
    }
    box(0,floor-7,w,5,0xb9f536);
    box(0,floor-9,w,2,0xfdff9e);
    flag(w-(big?37:23),floor-(big?49:23),big?34:21,big?26:14);

    const char *title="WORLD 1";
    int gap=big?4:2;
    int tx=(w-measure(title,sz)-gap*6)/2, ty=big?80:45;
    int z=big?2:1;
    for (int layer=0; layer<6; ++layer) {
        int x=tx;
        const int offset[]={3*z,-z,z,-z,-2*z,-z};
        const int edge[]={2*z,2*z+1,z,z,0,0};
        const Color shade[]={0x061838,INK,0xed8216,0xffd735,0xffffc9,0xffd735};
        for(int i=0; title[i]; ++i) {
            char one[]={title[i],0};
            int y=ty+(i==1||i==4?-z:0);
            words(x,y+offset[layer],sz,one,shade[layer],edge[layer]);
            x+=advance(title[i])*sz+gap;
        }
    }
    const char *line="NSMB Wii / 3DS Edition";
    int size=big?2:1;
    int a=measure(line,size)+24;
    roundbox((w-a)/2,crest,a,12+7*size,8,INK);
    center(crest+6,size,line,WHITE);
    sparkle((w-a)/2-12,crest+6+3*size,big?10:6);
    sparkle((w+a)/2+12,crest+6+3*size,big?10:6);
    int sy=big?158:91;
    a=big?174:114;
    roundbox((w-a)/2,sy+2,a,12+7*size,7,INK);
    roundbox((w-a)/2,sy,a,12+7*size,7,0xc5263b);
    box((w-a)/2+6,sy+1,a-12,2,0xff7675);
    center(sy+6,size,"SD CARD SETUP",WHITE);
}
static void key(int x, const char *k, const char *action, Color c) {
    disk(x,213,15,0x071c3f); disk(x,211,15,WHITE); disk(x,211,13,c);
    words(x-5,204,2,k,WHITE,0); words(x+23,204,2,action,WHITE,0);
}
static void line(int y, const char *s, Color c) {
    center(y, measure(s,2) <= 286 ? 2 : 1, s, c);
}

void draw_menu(uint8_t *p, const Screen *s) {
    canvas(p,320,240);
    box(0,0,w,h,BLUE);
    for (int y=0; y<h; y+=16)
        for (int x=0; x<w; x+=16)
            if ((x^y)&16) box(x,y,16,16,0x1169b5);
    roundbox(8,12,304,170,11,INK);
    roundbox(8,8,304,170,11,0xf2fbff);
    bool active = (s->status >= CHECKING && s->status <= VERIFYING) || s->status == PAUSED;
    bool problem = s->status >= COLLISION;
    Color accent = problem ? RED : s->status==READY ? GREEN : BLUE;
    char msg[64];
    const char *headline = "World 1 Setup";
    const char *phase = "";
    const char *body[4] = {"For USA digital Gold", "1. Prepare the SD here.", "2. Run GodMode9 next.", "Your saves stay intact."};
    switch (s->status) {
    case CHECKING: phase="Checking your SD card"; break;
    case COPYING: phase="Copying to your SD card"; break;
    case VERIFYING: phase="Verifying the SD copy"; break;
    case PAUSED: headline="Setup paused"; phase="Resume from here."; break;
    case INTRO: headline="World 1 Setup 0.1.2"; break;
    case READY:
        headline = "Ready for GodMode9";
        body[0] = "SD setup 100% verified";
        body[1] = "Power off. Hold START";
        body[2] = "while powering on.";
        body[3] = "HOME > Scripts > World1";
        break;
    case CANCELLED:
        headline="Setup stopped";
        body[0]="Safe to exit.";
        body[1]="Press A to try again.";
        body[2]="Verified files stay";
        body[3]="on your SD card.";
        break;
    case COLLISION:
        headline="File already exists";
        body[0]="Different file on SD";
        body[1]=s->file;
        body[2]="Back it up and move it";
        body[3]="before trying again.";
        break;
    case NO_SPACE:
        headline="More space needed";
        snprintf(msg,sizeof msg,"%lu MiB free / %lu needed",
                 (unsigned long)(s->free_bytes/MIB),(unsigned long)((s->required+MIB-1)/MIB));
        body[0]=msg;
        body[1]="Free space on your SD.";
        body[2]="Do not remove the SD";
        body[3]="with the console on.";
        break;
    case SD_ERROR: case PACK_ERROR: case HASH_ERROR:
        headline=s->status==SD_ERROR?"Check your SD card":
                 s->status==HASH_ERROR?"Check failed":"Check setup app";
        body[0]=s->file?s->file:"Could not open storage.";
        body[1]=s->status==PACK_ERROR?"Reinstall Setup in FBI.":"Check the SD and retry.";
        body[2]="Your game and saves";
        if(s->error) snprintf(msg,sizeof msg,"are safe. Error %d",s->error);
        body[3]=s->error?msg:"are unchanged.";
        break;
    }
    line(24,headline,accent);
    box(24,49,272,2,0xc4e5f5);
    if (active) {
        char label[48];
        unsigned pct=setup_percent(s);
        snprintf(label,sizeof label,"Overall progress  %u%%",pct);
        line(64,label,INK);
        if (s->number==s->total && (s->status==COPYING || s->status==VERIFYING))
            phase="Finishing setup";
        line(88,phase,BLUE);
        roundbox(24,113,272,20,6,INK);
        box(28,117,264,12,0xcbe2ef);
        box(28,117,264*pct/100,12,0x2ba449);
        box(28,117,264*pct/100,4,0x80e341);
        line(146,s->status==PAUSED?"Exit stops this copy.":"Keep the power on.",INK);
    } else {
        for(unsigned i=0; i<4; ++i)
            line(63+26*i,body[i],i==0?accent:(i==3 && s->status==READY?GREEN:INK));
    }
    box(0,186,w,54,INK);
    box(0,186,w,2,0x3fa1cd);
    if (s->status==INTRO || s->status==PAUSED || s->status==CANCELLED) {
        key(38,"A",s->status==INTRO?"Prepare SD":s->status==PAUSED?"Resume":"Retry",GREEN);
        key(227,"B","Exit",RED);
    } else if (active) {
        key(126,"B","Pause",RED);
    } else {
        key(126,"B","Exit",RED);
    }
}
