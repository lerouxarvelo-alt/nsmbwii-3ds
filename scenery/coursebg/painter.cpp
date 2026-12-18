// Reproject source geometry into the existing depth layers of a Gold backdrop.
// This is a build-time tool. Nothing new runs on the console.
#include <cstring>
#define main maps_entry
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wreturn-type"
#endif
#include "../raster.cpp"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
#undef main

namespace packer {
#define main tiles_entry
#include "../../tiles/bake.cpp"
#undef main
}
namespace {
constexpr int samples=4;
using RGB=std::array<byte8,4>;
using Tri=std::array<unsigned,3>;

C lit(C t, float nx, float ny, float nz, C vc, int kind, float y, float x) {
    float alpha=t.a*vc.a/255.f;
    float inv=1.f/std::sqrt(std::max(1.e-6f,nx*nx+ny*ny+nz*nz));
    nx*=inv; ny*=inv; nz*=inv;
    float sun=sat(-.49f*nx+.64f*ny+.59f*nz);
    if(kind>=120 && kind<=124) {
        // Matte and glossy facets use separate material passes in the
        // source mesh. Preserve their local normals and surface break-up.
        float plane=sat(.29f+ny*.64f+nx*.43f+nz*.40f);
        float grain=(t.r+t.g+t.b)/3.f;
        if(kind==120 || kind==121) {
            float level=kind==120?.55f:.92f;
            t=(rgb(8,18,32)+rgb(48,43,50)*plane+rgb(14,16,21)*(grain/130.f))*level;
            if(kind==120)t=t*(.4f+.60f*vc.r/128.f);
            else {
                float rim=sat(.65f*ny+.51f*nx+.24f)+.42f*sat(ny*3.f);
                float shaft=sat(1.f-7.6f*fabsf(x-.553f));
                float lip=sat(1.f-3.7f*fabsf(y-.69f));
                t=t+rgb(26,32,37)*rim*(.22f+.12f*shaft*lip);
            }
        } else if(kind==122) {
            t=(rgb(19,15,48)+rgb(16,20,28)*plane+rgb(40,40,43)*(grain/98.f)*sat(nz+.4f));
        } else if(kind==123) {
            t=mix(rgb(66,141,149),rgb(125,194,140),sat(grain/144.f));
            alpha*=1.47f+sat((vc.a-102.f)/26.f)*.57f;
        } else if(kind==124) {
            t=rgb(22,23,56)+rgb(19,19,27)*(grain/80.f);
        }
    }else if(kind==101 || kind==103) {
        float fill=kind==101?.71f:.68f;
        t=t*((fill+.32f*sun)*(.46f+.54f*vc.r/255));
        t=mix(t,rgb(184,219,245),.065f);
        if(kind==101) {
            float terracotta=sat((t.r-t.g-12)*.02f);
            C wall=rgb(108+1.37f*(t.r-139),130+1.37f*(t.g-142),133+1.39f*(t.b-143));
            C roof=rgb(143+1.55f*(t.r-128),111+1.49f*(t.g-143),104+1.52f*(t.b-148));
            t=mix(wall,roof,terracotta);
        }
    }else if(kind==102 || kind==108) {
        t=rgb(t.r*.95f,t.g*1.02f,t.b)*(.75f+.30f*sun);
        t=mix(t,rgb(194,220,238),kind==108?.24f:.23f);
    }else if(kind==104) {
        t=mix(t,rgb(194,213,238),.11f);
    }else if(kind==105) {
        // B_nohara_sora's I8 ramp drives the clear-sky to horizon mix.
        t=mix(rgb(134,204,255),rgb(255,255,255),sat((254-t.r)/204.f));
        alpha=255;
    }else if(kind==109 || kind==115) {
        t=mix(t,rgb(231,249,255),kind==109?.20f:.50f);
        if(kind==115)alpha*=.52f;
    }else if(kind>=116 && kind<=118) {
        t=t*((.76f+.28f*sun)*(.64f+.36f*vc.r/255));
        t=mix(t,rgb(171,221,232),.13f);
    }else if(kind==119) {
        t=rgb(120+(t.r-117)*1.25f,120+(t.g-114)*1.24f,120+(t.b-114)*1.26f);
    }else if(kind==106) {
        t=mix(t*1.10f,rgb(219,241,255),.41f);
    }else if(kind==107) {
        t=mix(t,rgb(180,224,245),.32f);
    }else if(kind==110) {
        alpha*=.47f;
        t=mix(t,rgb(153,218,255),.33f);
    }else if(kind>=111 && kind<=114) {
        t=t*(.68f+.40f*sun);
        t=mix(t,rgb(189,224,247),.19f+.12f*sat(y));
    }else
    if(kind>=11 && kind<=14) {
        // Compensate for the Wii colour stage before the Gold material and fog.
        if(kind==11)t=rgb(88+(t.r-120)*1.36f,12+1.05f*t.g,55+(t.b-68)*1.18f);
        if(kind==12)t=rgb(t.r,108+(t.g-197)*2.9f,144+(t.b-197)*1.80f);
        if(kind==13)t=rgb(245+(t.r-245)*1.35f,189+(t.g-231)*1.4f+max(0.f,t.b-174)*.78f,75+(t.b-163)*1.69f);
        if(kind==14)t=rgb(47+(t.r-71)*1.2f,t.g,t.b+4);
        // The source hills have rounded caps. Bake directional lighting so
        // the native rotating billboards keep their shape at small sizes.
        float light=.735f+.35f*sun;
        float rim=powf(1-sat(nz),2.f);
        float highlight=powf(sat(-.32f*nx+.60f*ny+.73f*nz),30.f);
        t=t*light + rgb(1,5,23)*(1-sun);
        t=mix(t,rgb(255,255,242),.50f*highlight);
        t=mix(t,rgb(170,236,254),.52f*rim);
        t=mix(t,rgb(158,226,248),.025f+.10f*sat(y));
    } else if(kind==80) {
        float gain=.76f+.36f*sun;
        t=rgb(t.r*.97f,t.g*.95f,t.b*1.03f)*gain;
        t=mix(t,rgb(255,204,115),.07f);
    } else if(kind==81) {
        t=rgb(t.r*vc.r/255,t.g*vc.g/255,t.b*vc.b/255)*(.63f+.43f*sun);
    } else if(kind==82) {
        float gain=.51f+.53f*sun;
        t=rgb(t.r*1.08f,t.g*1.01f,t.b)*gain;
    } else if(kind==83) {
        alpha=t.r;
        t=rgb(245,216,190);
    } else if(kind==90 || kind==91) {
        float gain=.64f+.51f*sun;
        t=rgb(t.r*vc.r/255,t.g*vc.g/255,t.b*vc.b/255)*gain;
        float light=sat(ny+.25f*sun);
        t=rgb(t.r*.91f+27*light,t.g*1.10f+14*light,t.b*.64f);
        if(kind==91)t=t*.82f;
        t=mix(t,rgb(0,94,97),.12f+.09f*sat(y));
    } else if(kind==92) {
        float gain=.63f+.46f*sun;
        t=rgb(t.r*vc.r/255,t.g*vc.g/255,t.b*vc.b/255)*gain;
        t=mix(t,rgb(19,76,72),.17f);
    } else if(kind==60) {
        float gain=.79f+.54f*sun;
        t=rgb(t.r*vc.r/255,t.g*vc.g/255,t.b*vc.b/255)*gain;
        t=mix(t,rgb(129,200,255),.19f+.07f*sat(y));
    } else if(kind==61) {
        float gain=.79f+.32f*sun;
        t=rgb(.94f*t.r,t.g,t.b*1.07f)*gain;
        t=mix(t,rgb(131,196,255),.17f+.12f*sat(y));
    } else if(kind==62) {
        t=mix(t* (.81f+.28f*sun),rgb(146,210,255),.16f);
    } else if(kind==70) {
        float scale=(.50f+.73f*sun)*(.25f+.75f*vc.r/220.f);
        float warmth=.47f+.51f*sat(y);
        float redLight=sat(-ny)*sat(y);
        t=rgb(t.r*1.45f,t.g*(1.f-.41f*warmth),t.b*(.66f-.43f*warmth))*scale;
        t=t+rgb(36,5,1)*(redLight+.27f*sat(y));
    } else if(kind==71) {
        float glow=sat(ny)*sat(ny);
        t=rgb(186+.19f*t.r+24*glow,36+.63f*t.g+63*glow+24*sun,9+25*glow);
    } else if(kind==72) {
        float gain=(.68f+.64f*sun)*(.44f+.56f*vc.r/210.f);
        t=rgb(1.27f*t.r,t.g,.74f*t.b)*gain;
    } else if(kind==40 || kind==41 || kind==42) {
        float gain=(.66f+.50f*sun);
        t=rgb(t.r*vc.r/255,t.g*vc.g/255,t.b*vc.b/255)*gain;
        if(kind==40){
            t=mix(t,rgb(86,202,245),.17f+.19f*sat(y));
        }else{
            t.g*=1.09f;
            t=mix(t,rgb(126,239,255),kind==41?.14f:.35f);
        }
    } else if(kind==43) {
        t=mix(t,rgb(153,232,243),.28f);
    } else if(kind==44) {
        t=mix(t,white,.37f);
    } else if(kind==50) {
        float gain=(.59f+.85f*sun)*(.48f+.52f*vc.r/255);
        t=rgb(t.r*1.11f,t.g*1.08f,t.b)*gain;
        float cap=sat((ny-.12f)*1.7f);
        t=mix(t,rgb(245,221,177),cap*.27f);
        float spec=powf(sat(-.51f*nx+.53f*ny+.67f*nz),20.f);
        t=mix(t,rgb(255,252,235),spec*.28f);
        t=mix(t,rgb(147,191,244),.02f+.065f*sat(y)*sat(y));
    } else if(kind==51) {
        alpha=t.r;
        t=white;
    } else if(kind==30 || kind==31) {
        // Coral formations need local light and depth falloff. Painted
        // vertices distinguish tube, finger and plate coral in the source.
        float gain=.73f+.66f*sun;
        t=rgb(t.r*vc.r/255,t.g*vc.g/255,t.b*vc.b/255)*gain;
        // The blue cast in the native fog compounds with the original
        // water filter. Keep enough coral pink and lavender in the near reef.
        float warm=sat((vc.r-vc.b)*.01f);
        float plate=sat((t.g-t.r)*.014f);
        t.r=t.r*1.14f+24.f*warm;
        t.g=t.g*.97f;
        t.b=t.b*1.14f+37.f*plate;
        t=t+rgb(2,6,12)*(1-sun);
        float rim=powf(1-sat(nz),2.f);
        t=mix(t,rgb(130,237,255),.10f*rim);
        float water=(kind==30?.11f:.19f)+.12f*sat(y);
        t=mix(t,rgb(12,164,203),water);
    } else if(kind==32) {
        t=mix(t,rgb(0,185,208),.10f+.24f*sat(y));
    } else if(kind==33) {
        t=mix(t,rgb(18,123,174),.58f);
        alpha*=.52f;
    } else if(kind==2 || kind==3 || kind==4) {
        // Grass (2), fringe (3), soil (4). Retain the vertex-painted shadows.
        float shade=.72f+.32f*sun;
        t.r*=shade*(.58f+vc.r*.42f/255);
        t.g*=shade*(.68f+vc.g*.32f/255);
        t.b*=shade*(.65f+vc.b*.35f/255);
        if(kind!=4) t=rgb(.90f*t.r,1.20f*t.g,1.03f*t.b);
        t=mix(t,rgb(124,202,238),.09f);
    } else if(kind==5) {
        // Petals and bushes have their own painted shading.
        t=mix(t,rgb(153,221,245),.065f);
    } else if(kind==6) {
        t=mix(t,rgb(156,230,255),.40f);
        alpha*=.83f;
    } else if(kind==7) {
        t=mix(t,rgb(144,223,251),.49f);
    } else if(kind==8) {
        t=mix(t,rgb(110,214,232),.24f);
    }
    t.a=alpha;
    return t;
}

// Read a native ETC1(A4) page for materials whose silhouette is also cut
// into the model. The old alpha and the new surface must share that edge.
std::vector<C> readNative(int w,int h,int format){
    assert(format==12||format==13);
    std::vector<C> decoded(w*h);
    for(int y=0;y<h;y+=8)for(int x=0;x<w;x+=8)
    for(int j=y;j<y+8;j+=4)for(int i=x;i<x+8;i+=4){
        uint64_t alpha=format==13?get<uint64_t>():~uint64_t(0);
        uint32_t lo=get<uint32_t>(),hi=get<uint32_t>();
        int base[2][3];
        for(int k=0;k<3;k++){
            int v=hi>>(24-8*k)&255;
            if(hi&2){
                int a=v>>3,d=v&7;
                int b=a+(d<4?d:d-8);
                base[0][k]=(a<<3)|(a>>2);
                base[1][k]=(b<<3)|(b>>2);
            }else{
                base[0][k]=17*(v>>4);
                base[1][k]=17*(v&15);
            }
        }
        for(int u=0;u<4;u++)for(int v=0;v<4;v++){
            int n=u*4+v;
            int side=((hi&1)?v:u)/2;
            int table=hi>>(side?2:5)&7;
            int m=((lo>>n)&1)|(((lo>>(n+16))&1)<<1);
            int amount=packer::steps[table][m];
            auto channel=[&](int k){return clamp(base[side][k]+amount,0,255);};
            decoded[(j+v)*w+i+u]=rgb(channel(0),channel(1),channel(2),17*((alpha>>(4*n))&15));
        }
    }
    return decoded;
}

void combine(std::vector<C> &img,const std::vector<C> &native,int mode){
    for(size_t i=0;i<img.size();i++){
        C rock=img[i],base=native[i];
        if(mode==80){
            float strength=sat(rock.a/255.f);
            if(base.a>8)strength*=.75f;
            img[i]=mix(base,rock,strength);
            img[i].a=max(base.a,rock.a);
        }else if(mode==92){
            if(i<256*128)img[i]=base;
        }else if(mode==90){
            img[i]=mix(base,rock,sat(rock.a/255.f));
            img[i].a=max(base.a,rock.a);
        }else if(mode==60){
            // Reuse the native trunk underneath the source snow-laden boughs.
            if(base.r>base.b*1.35f && base.r>base.g && base.a>15){
                img[i]=mix(base,rock,sat(rock.a/255.f));
                img[i].a=max(base.a,rock.a);
            }
        }else if(mode==20){
            float gain=.88f+.43f*sat(rock.b/65.f);
            img[i]=rgb(base.r*gain+rock.r*.39f,base.g*(gain+.11f)+rock.g*.66f,
                       base.b*(gain+.13f)+rock.b*.58f,base.a);
        }else if(mode==21 || mode==22){
            float gain=.81f+.50f*sat(rock.b/110.f);
            img[i]=rgb(base.r*gain+rock.r*.28f,base.g*gain+rock.g*.40f,
                       base.b*gain+rock.b*.32f,base.a);
        }
    }
}

struct Sheet {
    int w,h,sw;
    std::vector<C> buffer;
    std::vector<float> z;
    bool gate=false;
    Sheet(int x,int y):w(x),h(y),sw(w*samples),buffer(sw*h*samples),z(sw*h*samples,-1.e9f){}
    void draw(){
        int image=get<int>(),uMode=get<int>(),vMode=get<int>(),kind=get<int>();
        int x0=get<int>(),y0=get<int>(),x1=get<int>(),y1=get<int>();
        int nv=get<int>(),nt=get<int>();
        assert(x0>=0 && x1<=w && y0>=0 && y1<=h);
        assert(image>=0 && image<int(textures.size()));
        if(kind==101) gate=true;
        const Texture &texture=textures[image];
        auto pts=many<Record>(nv);
        auto faces=many<Tri>(nt);
        for(auto &a:pts){a.x*=samples; a.y*=samples;}
        for(const auto &ids:faces){
            const Record &a=pts.at(ids[0]),&b=pts.at(ids[1]),&c=pts.at(ids[2]);
            int l=std::max(samples*x0,int(std::min({a.x,b.x,c.x})));
            int r=std::min(samples*x1-1,int(std::max({a.x,b.x,c.x})));
            int t=std::max(samples*y0,int(std::min({a.y,b.y,c.y})));
            int bottom=std::min(samples*y1-1,int(std::max({a.y,b.y,c.y})));
            if(l>r || t>bottom)continue;
            float ux=b.x-a.x,uy=b.y-a.y,vx=c.x-a.x,vy=c.y-a.y;
            float det=ux*vy-uy*vx;
            if(fabsf(det)<.0001f)continue;
            float inv=1.f/det;
            for(int y=t;y<=bottom;y++)for(int x=l;x<=r;x++){
                float dx=x+.5f-a.x,dy=y+.5f-a.y;
                float j=(dx*vy-dy*vx)*inv,k=(dy*ux-dx*uy)*inv,i=1-j-k;
                if(std::min({i,j,k})<-1.e-5f)continue;
#define ATTR(q) (a.q*i+b.q*j+c.q*k)
                int index=y*sw+x;
                float depth=ATTR(z);
                if(z[index]>depth)continue;
                C tc=texture.at(ATTR(u),ATTR(v),uMode,vMode);
                if(tc.a<1)continue;
                C vc=rgb(ATTR(r),ATTR(g),ATTR(b),ATTR(a));
                C color=lit(tc,ATTR(nx),ATTR(ny),ATTR(nz),vc,kind,
                            (y/(float)samples-y0)/(y1-y0), (x/(float)samples-x0)/(x1-x0));
#undef ATTR
                float opacity=sat(color.a/255);
                auto &d=buffer[index];
                color.a=255.f;
                if(kind==123) {
                    d=rgb(d.r+color.r*opacity,d.g+color.g*opacity,d.b+color.b*opacity);
                } else d=mix(d,color,opacity);
                if(opacity>.5f)z[index]=depth;
            }
        }
    }
    std::vector<C> resolve(float blur)const {
        std::vector<C> raw(w*h);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            C p{};
            for(int j=0;j<samples;j++)for(int i=0;i<samples;i++)
                p=p+buffer[(y*samples+j)*sw+x*samples+i];
            raw[y*w+x]=p*(1.f/(samples*samples));
        }
        if(blur>0){
            for(int pass=0;pass<2;pass++){
                auto tmp=raw;
                for(int y=0;y<h;y++)for(int x=0;x<w;x++){
                    float total=0;
                    C p{};
                    for(int i=-3;i<=3;i++){
                        float weight=expf(-.5f*i*i/(blur*blur));
                        int ox=clamp(x+(pass?i:0),0,w-1),oy=clamp(y+(pass?0:i),0,h-1);
                        p=p+tmp[oy*w+ox]*weight;
                        total+=weight;
                    }
                    raw[y*w+x]=p*(1.f/total);
                }
            }
        }
        for(auto &p:raw)if(p.a>.05f){
            float a=p.a;
            p=p*(255.f/a);
            p.a=a;
        }
        if(gate && w==256 && h==128) {
            const auto original=raw;
            // Counteract the native bilinear pass along high-frequency
            // brick edges. Do not push light out into transparent texels.
            for(int y=3;y<96;++y)for(int x=49;x<185;++x) {
                int i=y*w+x;
                auto &p=raw[i];
                if(p.a<254 || original[i-1].a<254 || original[i+1].a<254 ||
                   original[i-w].a<254 || original[i+w].a<254)continue;
                C neighbors=original[i-1]+original[i+1]+original[i-w]+original[i+w];
                float gain=p.r>p.g+15?.22f:.11f;
                p=p*(1+4*gain)+neighbors*(-gain);
                p.a=255;
            }
        }
        return raw;
    }
    static int channel(float v){return clamp(int(v+.5f),0,255);}
    static std::vector<C> shrink(const std::vector<C>& raw, int w, int h) {
        std::vector<C> small(w*h);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            C sum{};
            float alpha=0;
            for(int j=0;j<2;j++)for(int i=0;i<2;i++){
                C p=raw[(2*y+j)*(2*w)+2*x+i];
                sum=sum+p*p.a;
                alpha+=p.a;
            }
            if(alpha>0)sum=sum*(1/alpha);
            sum.a=alpha*.25f;
            small[y*w+x]=sum;
        }
        return small;
    }
    static void save(const std::vector<C> &raw,int format,int w,int h) {
        assert(w<=512 && h<=512 && (w%8)==0 && (h%8)==0);
        assert(format==13 || format==12 || format==0 || format==4 || format==5);
        std::vector<RGB> pixels(w*h);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            int at=y*w+x;
            C p=raw[at];
            int alpha=channel(p.a);
            // Replicate border colours into zero-alpha texels so a bilinear
            // texture fetch cannot interpolate an opaque shape toward black.
            if(alpha<4){
                float total=0; C border{};
                for(int j=std::max(y-2,0);j<=std::min(y+2,h-1);j++)
                for(int i=std::max(x-2,0);i<=std::min(x+2,w-1);i++){
                    C q=raw[j*w+i];
                    float wt=q.a/(1.f+(x-i)*(x-i)+(y-j)*(y-j));
                    total+=wt;
                    border=border+q*wt;
                }
                if(total>.1f)p=border*(1.f/total);
            }
            int r=channel(p.r),g=channel(p.g),b=channel(p.b);
            pixels[at]={byte8(r),byte8(g),byte8(b),byte8(alpha)};
            int fitAlpha=std::max((alpha+8)/17,(r||g||b)?2:0);
            packer::target[y*512+x]={r,g,b,fitAlpha};
        }
        for(int y=0;y<h;y+=8)for(int x=0;x<w;x+=8){
            if(format==0 || format==4 || format==5){
                for(int m=0;m<64;m++){
                    int dx=(m&1)|((m>>1)&2)|((m>>2)&4);
                    int dy=((m>>1)&1)|((m>>2)&2)|((m>>3)&4);
                    auto &q=pixels[(y+dy)*w+x+dx];
                    if(format==0){
                        for(int c=3;c>=0;c--)putchar(q[c]);
                    }else if(format==4){
                        putchar(((q[2]+8)/17<<4)|((q[3]+8)/17));
                        putchar(((q[0]+8)/17<<4)|((q[1]+8)/17));
                    }else{
                        putchar(q[3]);
                        putchar((77*q[0]+150*q[1]+29*q[2]+128)/256);
                    }
                }
                continue;
            }
            for(int j=y;j<y+8;j+=4)for(int i=x;i<x+8;i+=4){
                byte8 block[16]={};
                packer::encode(block,i,j);
                if(format==13){
                    for(int u=0;u<4;u++)for(int v=0;v<4;v+=2){
                        int a=pixels[(j+v)*w+i+u][3],b=pixels[(j+v+1)*w+i+u][3];
                        putchar((a+8)/17|(((b+8)/17)<<4));
                    }
                }
                fwrite(block+8,1,8,stdout);
            }
        }
    }
};
}
int main(){
    fp=stdin;
    int count=get<int>();
    while(count-->0)textures.emplace_back();
    int sheets=get<int>();
    while(sheets-->0){
        int w=get<int>(),h=get<int>(),calls=get<int>(),outputs=get<int>();
        Sheet sheet(w,h);
        while(calls-->0)sheet.draw();
        while(outputs-->0){
            int fmt=get<int>();
            float blur=get<float>();
            int mode=get<int>();
            int dw=get<int>(),dh=get<int>();
            auto result=sheet.resolve(blur);
            if(mode)combine(result,readNative(w,h,fmt),mode);
            if(dw*2==w && dh*2==h)result=Sheet::shrink(result,dw,dh);
            assert(int(result.size())==dw*dh);
            Sheet::save(result,fmt,dw,dh);
        }
    }
    return fgetc(fp)!=EOF || ferror(stdout);
}
