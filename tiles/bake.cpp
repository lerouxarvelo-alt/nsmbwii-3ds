// Private tile baking helper. Input is an unpacked RGB5A3 atlas from a Wii stage.
// Output is a 512 by 512 Gold texture in PICA ETC1A4 8 by 8 macrotiles.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
using byte=uint8_t;
struct Pixel { int r,g,b,a; };
static Pixel target[512*512],wii[1024*256];
static byte in[524288],out[262144];
static inline int bound(int x,int y){return x<0?0:x>y?y:x;}
static inline int weight(int x,int i){
    const int left=x*6>i*5?x*6:i*5,right=x*6+6<i*5+5?x*6+6:i*5+5;
    return right>left?right-left:0;
}
static Pixel sample(int ox,int oy,int x,int y){
    int a=0,r=0,g=0,b=0;
    for(int i=x*6/5;i<(x*6+10)/5;i++) {
        for(int j=y*6/5;j<(y*6+10)/5;j++) {
            auto p=wii[(oy+j)*1024+ox+i];
            int w=weight(x,i)*weight(y,j)*p.a;
            a+=w;r+=p.r*w;g+=p.g*w;b+=p.b*w;
        }
    }
    if(a==0) return {0,0,0,0};
    return {(r+a/2)/a,(g+a/2)/a,(b+a/2)/a,(a+306)/612};
}
static void convert() {
    const byte* p=in;
    for(int y=0;y<256;y+=4)for(int x=0;x<1024;x+=4)
    for(int j=y;j<y+4;j++)for(int i=x;i<x+4;i++){
        int v=(p[0]<<8)|p[1]; p+=2;
        wii[j*1024+i]=(v&32768)?Pixel{
            (((v>>10)&31)*255+15)/31,(((v>>5)&31)*255+15)/31,((v&31)*255+15)/31,255
        }:Pixel{((v>>8)&15)*17, ((v>>4)&15)*17,(v&15)*17, (((v>>12)&7)*255+3)/7};
    }
    // Source cells include a four-pixel replicated edge. Gold has a two-pixel
    // edge. Filter each tile independently so adjacent art cannot bleed in.
    for(int k=0;k<256;k++){
        int ox=k%32*32+4,oy=k/32*32+4,dx=k%21*24,dy=k/21*24;
        for(int y=0;y<24;y++)for(int x=0;x<24;x++){
            target[(dy+y)*512+dx+x]=sample(ox,oy,bound(x-2,19),bound(y-2,19));
        }
    }
}
static constexpr int steps[8][4]={
    {2,8,-2,-8},{5,17,-5,-17},{9,29,-9,-29},{13,42,-13,-42},
    {18,60,-18,-60},{24,80,-24,-80},{33,106,-33,-106},{47,183,-47,-183}
};
struct Fit{int error;uint32_t base,selector;};
static inline int score(Pixel q,int r,int g,int b){
    int dr=q.r-r,dg=q.g-g,db=q.b-b;
    return (3*dr*dr+4*dg*dg+2*db*db)*q.a;
}
static Fit fit(const Pixel* src,int flip,int side){
    int count=0,sy=0,sr=0,sg=0,sb=0;
    Pixel p[8]; int ids[8];
    for(int i=0;i<16;i++) {
        if(((i>>(flip?1:3))&1)!=side || !src[i].a)continue;
        Pixel q=src[i];p[count]=q;ids[count++]=i;
        sy+=q.a;sr+=q.r*q.a;sg+=q.g*q.a;sb+=q.b*q.a;
    }
    Fit best={0,0,0};
    if(!sy)return best;
    best.error=0x7fffffff;
    uint32_t prev=~0U;
    int shifts[]={0,-6,6,-13,13}; for(int shift:shifts){
        int r=bound((sr+sy*(8+shift))/(sy*17),15);
        int g=bound((sg+sy*(8+shift))/(sy*17),15);
        int b=bound((sb+sy*(8+shift))/(sy*17),15);
        uint32_t base=uint32_t((r<<16)|(g<<8)|b)<<(side?8:12);
        if(base==prev)continue;prev=base;
        for(int t=0;t<8;t++) {
            int sum=0;uint32_t indices=0;
            int rr[4],gg[4],bb[4];
            for(int l=0;l<4;l++){
                int s=steps[t][l];rr[l]=bound(r*17+s,255);gg[l]=bound(g*17+s,255);bb[l]=bound(b*17+s,255);
            }
            for(int k=0;k<count;k++) {
                int small=0x7fffffff,which=0;
                for(int l=0;l<4;l++){
                    int e=score(p[k],rr[l],gg[l],bb[l]);
                    if(e<small){small=e;which=l;}
                }
                sum+=small;
                if(sum>=best.error)break;
                indices|=uint32_t((which&1)|((which>>1)<<16))<<ids[k];
            }
            if(sum<best.error)best={sum,base|(uint32_t(t)<<(side?2:5)),indices};
        }
    }
    return best;
}
static void encode(byte* dst,int sx,int sy){
    Pixel pix[16];uint64_t alpha=0;
    for(int x=0;x<4;x++)for(int y=0;y<4;y++){
        int i=x*4+y;pix[i]=target[(sy+y)*512+sx+x];
        alpha|=uint64_t(pix[i].a)<<(i*4);
    }
    if(!alpha)return;
    int best=0x7fffffff;uint32_t lo=0,hi=0;
    for(int flip=0;flip<2;flip++){
        Fit a=fit(pix,flip,0),b=fit(pix,flip,1);
        if(a.error+b.error<best){
            best=a.error+b.error;lo=a.selector|b.selector;hi=a.base|b.base|flip;
        }
    }
    for(int i=0;i<8;i++) dst[i]=alpha>>(8*i);
    for(int i=0;i<4;i++){dst[8+i]=lo>>(8*i);dst[12+i]=hi>>(8*i);}
}
int main(){
    if(fread(in,1,sizeof in,stdin)!=sizeof in || fgetc(stdin)!=EOF)return 2;
    convert();byte* ptr=out;
    for(int y=0;y<512;y+=8)for(int x=0;x<512;x+=8)
    for(int dy=0;dy<8;dy+=4)for(int dx=0;dx<8;dx+=4){
        encode(ptr,x+dx,y+dy);ptr+=16;
    }
    return fwrite(out,1,sizeof out,stdout)==sizeof out?0:3;
}
