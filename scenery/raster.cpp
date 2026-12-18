// Software rasterizer for the supplied Wii world maps.
// Input is the geometry exported by render.py, output RGB 1x and 2x buffers.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <array>
#include <algorithm>
#include <cassert>
#include <string>
using namespace std;
using byte8=unsigned char;
static FILE* fp;
template<typename T> T get(){T a{};if(fread(&a,sizeof(a),1,fp)!=1)abort();return a;}
template<typename T> vector<T> many(size_t n){vector<T>a(n);if(n&&fread(a.data(),sizeof(T),n,fp)!=n)abort();return a;}
struct C {
 float r,g,b,a;
 C operator*(float x)const{return {r*x,g*x,b*x,a*x};}
 C operator+(C x)const{return {r+x.r,g+x.g,b+x.b,a+x.a};}
};
C rgb(float r,float g,float b,float a=255){return {r,g,b,a};}
C mix(C x,C y,float t){return x*(1-t)+y*t;}
static C white=rgb(255,255,255);
float sat(float v){return min(1.f,max(0.f,v));}
C rgb565(int c){return rgb(255*(c>>11)/31.f,255*((c>>5)&63)/63.f,255*(c&31)/31.f);}
C rgb5a3(int c){
 if(c&32768)return rgb(255*((c>>10)&31)/31.f,255*((c>>5)&31)/31.f,255*(c&31)/31.f);
 return rgb(17*((c>>8)&15),17*((c>>4)&15),17*(c&15),255*(c>>12)/7.f);
}
int word(const byte8* p){return p[0]*256+p[1];}
struct Texture {
 int w,h;vector<C> pixel;
 Texture(){
  w=get<int>();h=get<int>();int fmt=get<int>(),len=get<int>(),kind=get<int>(),plen=get<int>();
  auto raw=many<byte8>(len),pal=many<byte8>(plen);
  pixel.resize(w*h);
  auto put=[&](int x,int y,C c){if(x<w&&y<h)pixel[y*w+x]=c;};
  if(fmt==14){
   int off=0;
   for(int y=0;y<h;y+=8)for(int x=0;x<w;x+=8)
   for(int dy=0;dy<8;dy+=4)for(int dx=0;dx<8;dx+=4){
    assert(off+8<=len);
    auto* p=raw.data()+off;off+=8;
    int u=word(p),v=word(p+2);
    C a=rgb565(u),b=rgb565(v);
    C colors[4]={a,b,mix(a,b,u>v?.375f:.5f),u>v?mix(b,a,.375f):C{}};
    for(int j=0;j<4;j++)for(int i=0;i<4;i++)put(x+dx+i,y+dy+j,colors[(p[4+j]>>(6-2*i))&3]);
   }
  }else{
   int bw=(fmt<=2||fmt==9)?8:4,bh=fmt==0?8:4,off=0;
   for(int y=0;y<h;y+=bh)for(int x=0;x<w;x+=bw){
    int step=fmt==6?64:32;assert(off+step<=len);
    auto* p=raw.data()+off;off+=step;
    for(int j=0;j<bh;j++)for(int i=0;i<bw;i++){
     int k=j*bw+i;C q=white;
     if(fmt==0){int z=17*((p[k/2]>>(k%2?0:4))&15);q=rgb(z,z,z);}
     else if(fmt==1)q=rgb(p[k],p[k],p[k]);
     else if(fmt==2){int z=17*(p[k]&15);q=rgb(z,z,z,17*(p[k]>>4));}
     else if(fmt==3){int z=p[k*2+1];q=rgb(z,z,z,p[k*2]);}
     else if(fmt==4)q=rgb565(word(p+k*2));
     else if(fmt==5)q=rgb5a3(word(p+k*2));
     else if(fmt==6)q=rgb(p[k*2+1],p[k*2+32],p[k*2+33],p[k*2]);
     else if(fmt==9){assert(p[k]*2+2<=plen);int c=word(pal.data()+2*p[k]);q=kind==1?rgb565(c):rgb5a3(c);}
     else abort();
     put(x+i,y+j,q);
    }
   }
  }
 }
 static inline int wrap(int p,int n,int mode){
  if(!mode)return clamp(p,0,n-1);
  if(mode==1){p%=n;return p<0?p+n:p;}
  p%=n*2;if(p<0)p+=2*n;return p<n?p:2*n-p-1;
 }
 C at(float u,float v,int s,int t)const{
  float x=u*w-.5f,y=v*h-.5f;
  int i=int(floorf(x)),j=int(floorf(y));
  float a=x-i,b=y-j;
  int x0=wrap(i,w,s),x1=wrap(i+1,w,s),y0=wrap(j,h,t)*w,y1=wrap(j+1,h,t)*w;
  return mix(mix(pixel[y0+x0],pixel[y0+x1],a),mix(pixel[y1+x0],pixel[y1+x1],a),b);
 }
};
#ifndef TWIN_TEXTURE_ONLY
struct Record{float x,y,z,nx,ny,nz,u,v;byte8 r,g,b,a;};
struct Vertex{float x,y,d,u,v;C c;float height,sx,sy,gloss,rim;};
// Surface IDs mirror render.Surface. A v3 layer sets bit 31 and adds a
// surface word after its camera. Detail layers follow with a texture index.
// Older scene records and standalone actor renders have no surface word.
constexpr int atmosphereMask=1<<27, detailMask=1<<28, sandSpray=1<<29, fireJet=1<<30;
enum Material{
 Matte,Hill,Grass,Dune,Mushroom,Metal,Stone,Leaf,Cliff,Bloom,Trail,Pyramid,
 Star,Carpet,Arch,Snow,Beach,Pipe,Sky,Pine,Vista,Snowcap,CloudBank,CloudSheet,Orchard,Hedge,Rail,CutBank,Paving,Enamel,Fruit,Unmarked,Unlit
};
bool garden=false;
struct Layer{int detail=-1;int surface=0;int tx,ws,wt,flags,nv,nt;float scale,ox,oy,degrees,si,co;vector<Vertex>v;vector<array<unsigned,3>>t;};
constexpr int aa=4;
int world,width,height,X,Y,extra,sky=-1;
// Cylindrical perspective keeps path spacing constant throughout the pan.
// Invert only the perspective component for fog and the parallax mask.
float projectionInverse=0;
float depthScale(float d){return max(.68f,1.f-d*projectionInverse);}
float plainZ(float y,float d,const Layer& l){
 return l.co*d+l.si*(y-l.oy)/l.scale*depthScale(d);
}
vector<Texture> textures;
vector<Layer> layers;
vector<C> color;
vector<float> depth;
vector<byte8> surface;
// Sky and distant scenery can move a few subpixels independently. Keep
// interactive buildings and paths pinned, including the upper clouds.
enum Motion:byte8{Still,Water,Foliage,Cloud,Lava};
struct Mask{
 byte8 motion,parallax;
};
vector<Mask> masks;
Mask materialMask(const Layer& l,float y,float d){
 int f=l.flags,m=l.surface;
 byte8 motion=Still;
 float far=0.f;
 if(f&4)motion=(f&512)?Lava:Water;
 else if(f&fireJet)motion=Lava;
 else if(m==Leaf||m==Bloom||m==Pine||m==Orchard||m==Hedge||m==Fruit)motion=Foliage;
 else if(m==Sky||(world==1&&(f&atmosphereMask))||(f&(65536|131072|8388608))||(world==8&&(f&atmosphereMask)))motion=Cloud;
 if(world==9){
  if(f&(1|2))return {Cloud,255};
 }else if(world==1){
  float z=plainZ(y,d,l);
  far=sat((-z-433.f)/625.f);
  if(f&atmosphereMask)far=max(far,.92f);
 }else if(world==2){
  if(m==Vista)far=1.f;
 }else if(world==3){
  if(m==Snowcap||m==Pine)far=.45f*sat((106.f-y)/42.f);
 }else if(world==4){
  if(f&(131072|33554432))far=sat((115.f-y)/44.f);
 }else if(world==5){
  if(m==Vista)far=.88f;
  if(m==Leaf||m==Pine)far=.28f*sat((78.f-y)/62.f);
 }else if(world==6){
  if(f&4194304)far=.82f;
  if(f&65536)far=.56f;
 }else if(world==7){
  if(m==Hill)far=.42f;
  if(f&8388608)far=.84f;
 }else if(world==8){
  if(f&atmosphereMask)far=.96f;
  else if(m==Hill)far=.38f;
 }
 if(f&(16|32))far=0;
 return {motion,byte8(far*255.f+.5f)};
}

#include "grassland/light.inc"
C backdrop(float x,float y){
 if(garden)return grassland::sky(x*width,y*height);
 static const C top[]={C{},rgb(65,176,249),rgb(89,198,250),rgb(94,183,255),rgb(30,156,237),rgb(44,130,152),rgb(80,174,254),rgb(29,127,243),rgb(61,18,60),rgb(6,7,73)};
 static const C bot[]={C{},rgb(172,232,255),rgb(255,247,191),rgb(217,246,255),rgb(75,232,251),rgb(124,212,157),rgb(199,233,255),rgb(150,220,255),rgb(249,84,35),rgb(67,35,149)};
 C base=mix(top[world],bot[world],sat(y));

 if(extra>=0){
  auto &tex=textures[extra];
  if(world==1){
   // W2Sky is a monochrome ramp, applied to the clear-sky TEV colours.
   float t=tex.at(.5f,sat(y*2.1f+.015f),0,0).r/255.f;
   return mix(rgb(22,123,247),rgb(204,237,255),t);
  }
  if(world==2){
   C sand=tex.at(x*2.4f+.1f,y*8.f,1,1);
   return mix(sand,rgb(249,169,72),.16f);
  }
  if(world==4 && y>.83f){
   float q=tex.at(x*4,y*6,1,1).r/255;
   return mix(rgb(22,163,231),rgb(51,216,248),q*.42f);
  }
  if(world==8 && y<.35f){
   float q=tex.at(x*1.4f,y*9.f,1,1).r/255;
   return mix(rgb(89,33,73),rgb(196,75,57),q*.71f);
  }
  if(world==9){
   float q=tex.at(x,y,1,1).r/255;
   float h=.5f+.25f*sin(x*19.f+y*7.f)+.25f*cos(y*13.f-x*5.f);
   C stars=mix(rgb(3,5,55),rgb(46,28,148),h);
   if(sky>=0){
    C nebula=textures[sky].at(x*.72f+.17f,y*.52f+.14f,1,1);
    stars=mix(stars,nebula,.145f);
   }
   return mix(stars,white,sat(q*(.34f+2.f*q)));
  }
 }
 return base;
}
constexpr int shadowWidth=3744,shadowHeight=2880;
constexpr float shadowScale=.6f;
vector<float> roof;
bool casts(const Layer& l){
 return !(l.flags&(1|2|4|8|16|65536|131072|4194304|8388608|33554432));
}
void cast(const Layer& l){
 if(!casts(l))return;
 const Texture* tex=l.tx<0?nullptr:&textures[l.tx];
 for(auto ids:l.t){
  const Vertex &a=l.v[ids[0]],&b=l.v[ids[1]],&c=l.v[ids[2]];
  int xmin=max(0,(int)min({a.sx,b.sx,c.sx})),xmax=min(shadowWidth-1,(int)max({a.sx,b.sx,c.sx}));
  int ymin=max(0,(int)min({a.sy,b.sy,c.sy})),ymax=min(shadowHeight-1,(int)max({a.sy,b.sy,c.sy}));
  if(xmin>xmax||ymin>ymax)continue;
  float x1=b.sx-a.sx,x2=c.sx-a.sx,y1=b.sy-a.sy,y2=c.sy-a.sy;
  float area=x1*y2-x2*y1;
  if(fabs(area)<.00001f)continue;
  float inv=1.f/area;
  for(int y=ymin;y<=ymax;y++)for(int x=xmin;x<=xmax;x++){
   float dx=x+.5f-a.sx,dy=y+.5f-a.sy;
   float f1=(y2*dx-x2*dy)*inv,f2=(x1*dy-y1*dx)*inv,f0=1-f1-f2;
   if(min(f0,min(f1,f2))<-.00001f)continue;
   float h=a.height*f0+b.height*f1+c.height*f2;
   float &hi=roof[x+y*shadowWidth];
   if(h<=hi)continue;
   if(tex && !(l.flags&(262144|atmosphereMask))){
    float u=a.u*f0+b.u*f1+c.u*f2,v=a.v*f0+b.v*f1+c.v*f2;
    if(tex->at(u,v,l.ws,l.wt).a<120)continue;
   }
   hi=h;
  }
 }
}
float shade(float x,float y,float h){
 int i=int(x),j=int(y);
 if(i<8||j<8||i>=shadowWidth-8||j>=shadowHeight-8)return 0;
 const float* p=roof.data()+j*shadowWidth+i;
 float val=0;
 constexpr float bias=3;
 for(int k=-2;k<=2;k++)for(int dx=-2;dx<=2;dx++){
  float diff=p[k*shadowWidth+dx]-h;
  if(diff>bias)val+=sat((diff-bias)/9.f)*sat((650-diff)/300.f);
 }
 return val/25.f;
}

Layer readLayer(){
 Layer q;q.tx=get<int>();q.ws=get<int>();q.wt=get<int>();q.flags=get<int>();
 q.nv=get<int>();q.nt=get<int>();q.scale=get<float>();q.ox=get<float>();q.oy=get<float>();q.degrees=get<float>();
 if(unsigned(q.flags)>>31){
  q.surface=get<int>();
  if(q.surface<Matte||q.surface>Unlit)abort();
 }
 if(q.flags&detailMask){
  q.detail=get<int>();
  if(q.detail<0 || q.detail>=int(textures.size()))abort();
 }
 float co=cos(q.degrees*.01745329252f),si=sin(q.degrees*.01745329252f);
 auto records=many<Record>(q.nv);q.v.reserve(q.nv);
 q.si=si;q.co=co;
 for(Record a:records){
  if(world==4 && (q.flags&4) && a.z>220)a.z+=180;
  float x=q.scale*a.x+q.ox,y=q.scale*(si*a.z-co*a.y)+q.oy,d=co*a.z+si*a.y;
  if(world==1)y=q.oy+(y-q.oy)/depthScale(d);
  if(garden){
   // Match the measured horizon while leaving every game-space node, path,
   // door and flag on its shared original grid. All 3D calculations are
   // done at build time. The handheld scrolls the two planes independently.
   float far=grassland::soft((-a.z-470.f)/220.f);
   if(q.surface==Hill||q.surface==CloudBank||q.surface==CloudSheet)far=1.f;
   if(far>0){
    float depth=.885914f*a.z+.463850f*a.y;
    float sy=.463850f*a.z-.885914f*a.y;
    float projected=q.oy+.2960f*((sy+83.77f)/(1.f-depth/2245.f)-83.77f);
    y+=far*(projected-y);
   }
  }
  float mag=sqrt(a.nx*a.nx+a.ny*a.ny+a.nz*a.nz);
  float light=mag?(-.47f*a.nx+.79f*a.ny+.39f*a.nz)/mag:1.f;
  float lum=.79f+.33f*max(0.f,light)+.08f*min(0.f,light);
  if(q.flags&16){lum=1.05f;d+=1.1f;if(!a.r&&!a.g&&!a.b)a.r=a.g=a.b=255;}
  if(q.flags&16384)d+=1.8f;

  // Keep embedded rock ladders visible at the shallower map pitch.
  if(world==6 && (q.flags&16))d+=38.f;
  if(q.flags&67108864)d+=1080.f;
  if(q.flags&262144)lum*=.97f;
  if(q.flags&2){lum=1;d+=1.0f;}
  C c=rgb(a.r*lum,a.g*lum,a.b*lum,a.a);
  if(q.flags&256) {
   float soft=sat((lum-.7f)*1.7f)*.7f+float(a.r)/255*.3f;
   c=mix(rgb(115,151,221),rgb(255,255,255),sat(.14f+soft));
  }

  if(q.flags&262144)c=mix(c,rgb(176,223,168),.09f);
  if(q.flags&256)c=mix(c,rgb(138,178,236),.055f);
  // Broad sunlight, a cooler sky, and weak reflected ground light. Use
  // source normals and retain baked vertex colours, including contact tint.
  float gloss=0,rim=0;
  if(!(q.flags&(1|2|4|8|256|4096|524288|16777216)) && world!=9 && mag>.1f){
   float nx=a.nx/mag,ny=a.ny/mag,nz=a.nz/mag;
   float key=sat(-.56f*nx+.81f*ny+.18f*nz);
   float fill=sat(.85f*nx+.2f*ny+.47f*nz);
   float bounce=sat(-ny*.85f+nz*.43f);
   float top=sat(.5f*ny+.5f);
   float facing=sat(co*nz+si*ny);
   float side=1-facing;
   rim=side*side*sat(.6f*ny-.27f*nz+.5f);
   float highlight=sat(-.305f*nx+.803f*ny+.511f*nz);
   float gl=highlight*highlight; gl*=gl; gl*=gl;
   gloss=gl*gl;
   if(q.flags&16)key=key*(1-.62f)+.85f*.62f;
   float warm=world==2?.15f:0.f;
   float cold=world==5?.08f:0.f;
   float red=.38f+top*.14f+key*(.706f+warm)-cold+fill*.095f+bounce*.092f;
   float green=.4f+top*.15f+key*.635f+fill*.12f+bounce*.068f;
   float blue=.47f+top*.22f+key*.42f+fill*.21f+bounce*.025f;
   if(q.surface==Mushroom || q.surface==Stone || q.surface==Bloom){
    float lift=q.surface==Stone?.105f:.035f;
    red+=lift; green+=lift; blue+=lift;
   }
   if(world==1 && (q.flags&32)){
    // Doors, masonry and houses share a warm, high ambient map light.
    red=.44f+.78f*red;green=.43f+.77f*green;blue=.38f+.75f*blue;
   }
#ifdef AVATAR_LIGHT
   if(portrait) {
    // At map scale the brow casts the whole face into shadow under the
    // overhead scenery key. Fill from the camera and retain the warm
    // side on the cap, the cooler light along the opposite silhouette.
    float front=sat(.80f*nz+.32f*ny-.52f*nx);
    float soft=sat(.76f*nx+.37f*ny+.29f*nz);
    red=.68f+.50f*front+.10f*soft+.14f*top;
    green=.67f+.46f*front+.13f*soft+.14f*top;
    blue=.69f+.37f*front+.21f*soft+.12f*top;
   }
#endif
   c=rgb(a.r*red,a.g*green,a.b*blue,a.a);
  }
  float sx=(a.x+.59f*a.y+(q.flags&64?3400.f:0.f)+1600.f)*shadowScale;
  float sy=(a.z-.19f*a.y+3730.f)*shadowScale;
  q.v.push_back({x*aa,y*aa,d,a.u,a.v,c,a.y,sx,sy,gloss,rim});
 }
 q.t=many<array<unsigned,3>>(q.nt);
 return q;
}
// At contacts with the pit or river, mask the nearest plank once. Applying
// the mask separately to every side of each beam makes the deck opaque.
static vector<C> underRoute;
void raster(const Layer& l,bool distant=false){
 auto* tex=l.tx>=0?&textures[l.tx]:nullptr;
 for(auto ids:l.t) {
  const Vertex &a=l.v[ids[0]],&b=l.v[ids[1]],&c=l.v[ids[2]];
  if(garden){
   // Keep an entire peak on one plane. The nearest skyline occupies the
   // same ground as the castle. The far peaks come from a separate chain.
   bool behind=l.surface==CloudBank || (l.surface==Hill &&
          (a.sy+b.sy+c.sy)/(3*shadowScale)+.19f*(a.height+b.height+c.height)/3-3730.f < -604.f);
   if(behind!=distant)continue;
  }
  int xmin=max(0,int(min({a.x,b.x,c.x}))),xmax=min(X-1,int(max({a.x,b.x,c.x})));
  int ymin=max(0,int(min({a.y,b.y,c.y}))),ymax=min(Y-1,int(max({a.y,b.y,c.y})));
  if(l.flags&64)xmin=max(xmin,681*aa);
  if(l.flags&128)xmax=min(xmax,681*aa-1);
  if(xmin>xmax||ymin>ymax)continue;
  float x1=b.x-a.x,x2=c.x-a.x,y1=b.y-a.y,y2=c.y-a.y;
  float area=x1*y2-x2*y1;if(fabsf(area)<.0001f)continue;
  float inv=1.f/area;
  for(int y=ymin;y<=ymax;y++)for(int x=xmin;x<=xmax;x++){
   float dx=(x+.5f)-a.x,dy=(y+.5f)-a.y;
   float f1=(y2*dx-x2*dy)*inv,f2=(x1*dy-y1*dx)*inv,f0=(1-f1)-f2;
   if(min(f0,min(f1,f2))<-.000003f)continue;
   int k=y*X+x;float d=a.d*f0+b.d*f1+c.d*f2;
   if(d<depth[k]-.001f)continue;
   float u=a.u*f0+b.u*f1+c.u*f2,v=a.v*f0+b.v*f1+c.v*f2;
   C t=tex?tex->at(u,v,l.ws,l.wt):white;
   C vc=a.c*f0+b.c*f1+c.c*f2;
   C r=rgb(t.r*vc.r/255,t.g*vc.g/255,t.b*vc.b/255);
   float alpha=sat(t.a*vc.a/65025);
   float altitude=a.height*f0+b.height*f1+c.height*f2;
   if(l.flags&2){r=garden?rgb(32,32,8):rgb(24,38,68);alpha*=garden?.12f:.19f;}
   if(l.flags&262144){
    // Alpha-tagged leaf texture, soft green interior.
    C leaf=mix(rgb(8,108,51),rgb(129,218,55),sat((t.g-20)/225));
    r=mix(leaf,r,alpha*.66f);
    alpha=1;
   }
   if(world==3 && altitude< -52 && !(l.flags&(16|32|4096))){
    float fog=sat((-52-altitude)/85.f);
    r=mix(r,rgb(108,169,226),fog);
   }
   if(l.flags&524288){
    float fog=sat((-altitude-14)/108);
    r=mix(r,rgb(120,175,230),fog);
   }
   if(l.flags&1048576){
    float fog=sat((-10-altitude)/118);
    if(l.flags&4194304)fog=.46f+.54f*sat((-1020-altitude)/1290);

    r=mix(r,backdrop(float(x)/X,float(y)/Y),fog);
   }
   if(l.flags&2097152){
    C sand=backdrop(float(x)/X,float(y)/Y);
    r=mix(sand,r,.18f*sat((175-altitude)/120));
   }
   if(l.flags&4){
    if(l.flags&512){
     float h=t.r/255.f;
     float a=tex->at(u*1.45f+.2f,v*1.65f+.4f,1,1).r/255.f;
     float b=tex->at(u*3.5f,v*3.5f,1,1).r/255.f;
     float q=sat(.7f*h+.36f*a+.09f*b);
     r=mix(rgb(154,13,24),rgb(255,83,7),sat(q*1.68f));
     r=mix(r,rgb(255,224,47),sat((q-.56f)*2.4f));
    }else{
     float h=t.r/255.f;
     float a=tex->at(u*1.65f+.2f,v*1.85f+.4f,1,1).r/255.f;
     float b=tex->at(u*3.3f,v*3.7f,1,1).r/255.f;
     float q=h*.16f+a*.16f+b*.13f;
     if(l.detail>=0){
      auto &caustics=textures[l.detail];
      float foam=caustics.at(u*.92f+.3f,v*1.43f+.17f,1,1).r/255.f;
      q+=.12f*(foam-.5f);
     }
     if(l.flags&1024)r=mix(rgb(72,17,118),rgb(215,80,251),q*1.65f);
     else r=mix(rgb(10,121,220),rgb(42,239,255),.33f+q);
     float shine=sat((q-.39f)*19.f);
     r=mix(r,rgb(222,253,255),shine*.47f);
    }
   }
   if(l.flags&2048){
    C sand=backdrop(float(x)/X,float(y)/Y);
    r=mix(mix(rgb(78,35,11),rgb(187,103,20),sat(t.r/185)),sand,sat((t.r-3)/246));
    alpha=1;
   }
   if(l.flags&4096){
    float q=sat((t.r+t.g+t.b)/490.f);
    r=mix(rgb(49,137,210),rgb(177,246,255),.24f+q*.64f);
    if(l.flags&1){alpha=.31f;r=mix(r,white,.31f);}
   }
   if(l.flags&8192)alpha=max(alpha,.82f);
   if(l.flags&16384){r=mix(rgb(195,14,49),rgb(253,212,27),sat(t.r/255-.44f));}
   if(l.flags&32768){
    float z=v*42;
    r=mix(r,rgb(158+97*sin(z),158+97*sin(z+2.094f),158+97*sin(z+4.19f)),.76f);
   }
   if(l.flags&65536){alpha*=sat(t.r/255.f);r=mix(rgb(164,210,255),white,alpha);}
   if(l.flags&131072){alpha*=sat(t.r/255.f);r=mix(rgb(126,209,250),white,alpha);}
   if(l.flags&8){r=rgb(232,253,255);alpha*=.58f;}
   if(l.flags&8388608)r=mix(r,rgb(55,146,242),.3f);
   if(l.flags&33554432 && y<Y/5)r=mix(r,rgb(56,177,224),.85f);

   // W5 foliage uses texture alpha as a shading channel.
   if((l.flags&atmosphereMask)&&world==5)alpha=1;
   if((l.flags&atmosphereMask)&&world==8){
    float seed=t.r/255.f;
    r=mix(rgb(93,30,70),rgb(255,109,55),seed);
    alpha*=.35f;
   }
   if((l.flags&atmosphereMask)&&world==1){
    r=mix(r,white,.35f);
    alpha*=(garden?1.f:.82f)*sat((d-depth[k])/68.f);
   }
   if(l.detail>=0 && world==9){
    float value=t.r/255.f;
    float curve=(.5f+.35f*sin(float(x)/X*6.f)+.17f*(v-.5f));
    C tint=textures[l.detail].at(.5f,curve,0,1);
    r=mix(tint,white,value*.22f);
    alpha=sat(value*vc.a/255)*.75f;
   }
   if(l.flags&sandSpray){
    float value=t.r/255.f;
    r=mix(rgb(151,65,5),rgb(255,221,112),value);
    if(l.flags&1){alpha*=sat(value*1.35f);r=mix(r,rgb(255,240,181),.6f);}
   }
   if(l.flags&fireJet){
    float value=t.r/255.f;
    r=textures[l.detail].at(.5f,sat(.88f-value*.92f),0,0);
    if(l.flags&1)alpha*=sat(value*1.2f);
   }
   if(world==1&&l.surface==Stone&&(l.flags&32)){
    r.r+=13;r.g+=10;r.b+=4;
   }
   if(alpha<.09f)continue;
   float rim=f0*a.rim+f1*b.rim+f2*c.rim;
   float gloss=f0*a.gloss+f1*b.gloss+f2*c.gloss;
   float light=0;
   {
    const float fx=float(x)/X,fy=float(y)/Y;
    if(l.surface==Snow){
     r=rgb(37.f+.76f*r.r,65.f+.65f*r.g,121.f+.48f*r.b);
     if(world==3)r=mix(r,rgb(152,207,255),.11f);
    }
    if(l.surface==Beach){
     r=rgb(36.f+.82f*r.r,37.f+.73f*r.g,19.f+.69f*r.b);
    }
    if(l.surface==Pipe){
     r=rgb(11.f+r.r,24.f+1.16f*r.g,21.f+r.b);
     light=.21f*gloss+.22f*rim;
    }
    if(world==8 && !(l.flags&(1|4|fireJet|atmosphereMask))){
     float bounce=sat((-altitude+18.f)/200.f);
     r.r+=(22.f+50.f*bounce)*sat(1.15f-r.r/225.f);
     r.g+=9.f*bounce;r.b*=.975f;
    }

    if(l.surface==Hill){
     // Lift the colour of the shaded side with skylight.
     r=mix(r,rgb(171,237,255),.19f);
     r.r+=10.f; r.g+=7.f;
    }
    if(l.surface==Grass && world==1){
     // Keep striping from the source grass. Use the warmer World 1 grass ramp.
     float stripe=sat((t.r-120.f)/50.f);
     r.r*=.80f+stripe*.17f;
     r.g=r.g*.99f+4.f;
     r.b*=.80f;
    }
    if(l.surface==Grass && world==5){
     float sunshine=.5f+.26f*sin(fx*47.f+fy*9.f)+.21f*cos(fx*23.f-fy*8.f);
     float clearing=sat(sunshine)*sat(1.2f-abs(fy-.55f)*2.5f);
     r.r+=42.f*clearing;r.g*=.86f+.18f*clearing;r.b*=.65f;
    }
    if(l.surface==Cliff && world==1){
     r.r*=1.30f;r.g*=1.12f;r.b*=.81f;
    }
    if(l.surface==Dune){
     r.r=r.r*.88f+14.f;r.g=r.g*.89f+3.f;r.b*=.74f;
    }
    if(l.surface==Pyramid){r.g*=.96f;r.b*=.8f;}
    if(l.surface==Trail){
     r.r=r.r*.89f+8.f;r.g=r.g*.83f+2.f;r.b=r.b*.76f;
    }
    if(l.surface==Stone){
     r.r=11+r.r*.98f;r.g=15+r.g*.96f;r.b=19+r.b*.98f;
    }
    if(world==5&&(l.flags&atmosphereMask)){
     // Bring the scalloped source leaf texture around the treetop.
     float cut=.265f+v*.66f;
     C top=tex->at(u*.61f,cut,1,0);
     float edge=tex->at(u*.61f,cut+.018f,1,0).a-top.a;
     float light=sat(vc.g/290.f);
     float shade=sat((top.a/255.f-.5f+cut)*1.5f-.25f);
     float ridge=sat(-edge*.023f);
     C body=mix(rgb(5,61,66),rgb(22,159,69),sat((light-.25f)*1.65f));
     body=mix(body,rgb(154,236,61),sat((light-.72f)*2.8f));
     r=body*(.78f+.38f*shade+.095f*ridge);
     alpha=1;
    }
    if(world==9 && (l.flags&16777216)){
     float tile=sat((t.g-179.f)/63.f);
     float radius=(fx-.45f)*(fx-.45f)+(fy-.39f)*(fy-.39f);
     float sun=sat(1-radius*4);
     float wave=sin(18*fx+8*fy);
     C gold=mix(rgb(233,117,3),rgb(255,192,10),tile);
     gold=mix(gold,rgb(255,234,52),sun*.46f);
     r=mix(gold,rgb(255,252,187),sat(wave*.5f+.51f)*.17f+sun*.17f);
     float dx=u*2.f-floorf(u*2.f),dy=v*2.f-floorf(v*2.f);
     float glint=sat((.03f-min(dx,dy))*36.f);
     float seat=sat((max(dx,dy)-.975f)*41.f);
     r=mix(r,rgb(255,254,170),glint*.45f);
     r=mix(r,rgb(200,104,21),seat*.41f);
    }
    if(world==9 && (l.flags&16)){
     float sun=sat((t.g-153)/88);
     r=mix(rgb(160,48,10),rgb(255,162,7),sun);
    }
    if(world==9 && (l.flags&32768)){
     float a=7.f*(v-1.f);
     float shine=sat(1-fabs(a-.49f)*4.f);
     float shade=sat((a-.6f)*1.7f);
     C band=rgb(157+112*cos(39*a*.143f+1.f),158+113*cos(39*a*.143f-1.098f),159+118*cos(39*a*.143f-3.193f));
     r=mix(band,r,.32f);
     r=mix(r,white,.54f*shine*shine);
     r=mix(r,rgb(56,26,146),shade*.71f);
     float reflected=sat(1.f-abs(a-1.28f)*3.3f);
     r=mix(r,rgb(54,180,254),reflected*.58f);
     float edge=sat(1.f-abs(a-.95f)*6.4f);
     r=mix(r,white,edge*.68f);
    }

   }
   if(l.surface==Metal || l.surface==Mushroom)light+=.34f*gloss*gloss+.11f*gloss+.30f*rim;
   if(l.surface==Hill)light+=.17f*gloss*gloss+.25f*rim;
   if(l.surface==Stone || l.surface==Bloom)light+=.08f*gloss+.12f*rim;
   if(l.surface==Leaf)light+=.07f*gloss+.14f*rim;
#ifdef AVATAR_LIGHT
   if(portrait)light+=.10f*gloss+.09f*rim;
#endif
   r=mix(r,rgb(255,255,229),sat(light));
   if(garden)r=grassland::finish(l,r,t,vc,(float(x)/aa-l.ox)/l.scale,
      plainZ(float(y)/aa,d,l),altitude,u,v,gloss,rim,float(x)/aa,float(y)/aa,alpha);

   if(!roof.empty() && !(l.flags&(1|2|8|512|65536|131072|4194304|8388608|33554432))){
    float occlusion=shade(f0*a.sx+f1*b.sx+f2*c.sx,f0*a.sy+f1*b.sy+f2*c.sy,altitude);
    if(world==1)occlusion*=(l.flags&32)?.24f:(garden?.26f:.63f);
    if(world==7)occlusion*=.7f;
    if(world==6)occlusion*=sat((altitude+130.f)/190.f);
    if(world==3)occlusion*=sat((altitude+130.f)/150.f);
    r.r=r.r*(1-.425f*occlusion)+6.f*occlusion;
    r.g=r.g*(1-.344f*occlusion)+8.f*occlusion;
    r.b=r.b*(1-.23f*occlusion)+17.f*occlusion;
   }
   if(world==1 && !(l.flags&(4|8|16|32))){
    float z=plainZ(float(y)/aa,d,l);
    float fog=sat((-z-358.f)/670.f);
    C haze=mix(rgb(184,242,255),rgb(98,189,249),sat(fog));
    if(l.surface==Hill)fog*=.55f;
    if(garden){
     float fade=grassland::soft((-z-530.f)/505.f);
     fog=(l.surface==Hill)?fade*.40f:fade*.52f;
     haze=rgb(190,230,247);
    }
    if(l.flags&atmosphereMask)fog*=.37f;
    r=mix(r,haze,fog*.86f);
   }
   if(world==5 && !(l.flags&(4|8|16|32))){
    float fade=sat((.34f-float(y)/Y)*2.9f);
    r=mix(r,rgb(8,74,128),fade*fade*.31f);
   }
   if(garden && (l.surface==Unmarked || l.surface==Unlit)){
    if(alpha<.43f)continue;
    r=mix(underRoute[k],r,(l.surface==Unmarked?100.f:69.f)/255.f);
    alpha=1;
   }
   if(!(l.flags&(11|2048|65536|131072))){if(alpha<.43f)continue;alpha=1;}
   if(alpha>.92f){
    depth[k]=d;
    if(!surface.empty())surface[k]=(l.flags&32768)?Arch:(l.flags&16777216)?Star:(l.flags&16384)?Carpet:l.surface;
   }
   if(!masks.empty() && !(l.flags&2) && alpha>.28f)masks[k]=materialMask(l,float(y)/aa,d);
   color[k]=mix(color[k],r,alpha);
  }
 }
}
// Integrate the angles of pairs of opposing horizons. A tilted plane has
// opposite slopes and no occlusion. Concave edges reduce indirect light.
void contact(){
 float scale=layers.empty()?.3f:layers[0].scale;
 auto horizon=[=](float delta,float radius){
  float z=delta*scale;
  if(z< -38.f)return -1.f;
  float fade=sat((58.f-abs(z))/34.f);
  return z/sqrtf(z*z+radius*radius)*fade;
 };
 for(int y=0;y<Y;y+=2)for(int x=0;x<X;x+=2){
  int index=(y+1)*X+x+1;
  float center=depth[index];
  if(center< -1e6f)continue;
  float total=0;
  for(int r:{3,7,17,37}){
   int diag=int(r*.7071f+.5f);
   if(x<r||x>=X-1-r||y<r||y>=Y-1-r)continue;
   float value=0;
   for(int direction:{r,r*X,diag*(X+1),diag*(X-1)}){
    // Preserve smooth grass and dune slopes across mesh seams.
    if((surface[index]==Grass||surface[index]==Dune) &&
       surface[index]==surface[index-direction] && surface[index]==surface[index+direction])continue;
    float a=horizon(depth[index+direction]-center,r*.25f);
    float b=horizon(depth[index-direction]-center,r*.25f);
    value+=sat((a+b-.14f)*.83f);
   }
   total+=value*(r==37?.12f:r==17?.265f:r==7?.32f:.295f);
  }
  float q=min(1.f,total*(garden?.19f:.40f));
  if(q<=0)continue;
  for(int i:{index,index-1,index-X,index-X-1}){
   if(abs(depth[i]-center)>8.f)continue;
   C &c=color[i];
   c.r*=1-.52f*q;c.g*=1-.49f*q;c.b=c.b*(1-.38f*q)+3*q;
  }
 }
}

// Screen-space relief for the star floor. All silhouettes and tessellation
// are from the stage, including the rounded rainbow band.
void starlight(){
 struct Integral{
  int stride=X+1;
  vector<int> data;
  Integral():data((X+1)*(Y+1)){}
  float area(int x,int y,int radius)const{
   int l=max(0,x-radius),r=min(X,x+radius+1),t=max(0,y-radius),b=min(Y,y+radius+1);
   if(l>=r||b<=t)return 0;
   return float(data[l+t*stride]-data[r+t*stride]-data[l+b*stride]+data[r+b*stride])/((r-l)*(b-t));
  }
 }band,way;
 for(int y=0;y<Y;y++){
  int n=0,m=0;
  for(int x=0;x<X;x++){
   int k=y*X+x,j=y*(X+1)+x+1;
   n+=surface[k]==Arch; m+=surface[k]==Trail||surface[k]==Carpet;
   band.data[j+X+1]=band.data[j]+n;
   way.data[j+X+1]=way.data[j]+m;
  }
 }
 for(int y=0;y<Y;y++)for(int x=0;x<X;x++){
  int k=y*X+x;
  C &c=color[k];
  if(surface[k]==Star){
   float rim=band.area(x,y,aa*9);
   float dark=band.area(x-3,y-6,aa*4);
   float line=way.area(x-2,y-6,aa*2);
   float halo=way.area(x-3,y-9,aa*5);
   c=mix(c,rgb(254,106,29),sat(rim*1.15f));
   c=mix(c,rgb(160,57,17),sat(dark*.93f+line*.73f+halo*.52f));
  }else if(surface[k]==Trail || surface[k]==Carpet){
   float top=1-way.area(x-1,y-3,3),bot=1-way.area(x+1,y+3,3);
   float left=1-way.area(x-3,y,2),right=1-way.area(x+3,y,2);
   float glint=sat(.33f*left+.56f*top);
   c=mix(c,rgb(255,247,143),glint);
   c=mix(c,rgb(146,49,8),sat(bot*.45f+right*.21f));
  }else if(surface[k]==Matte){
   float halo=band.area(x,y,aa*15);
   float core=band.area(x,y,aa*5);
   c=mix(c,rgb(83,112,255),sat(halo*.92f));
   c=mix(c,rgb(193,247,255),sat(core*1.02f));
  }
 }
}

static byte8 pack(float f){return byte8(clamp(int(f+.5f),0,255));}
void save(int n){
 vector<byte8> line;
 line.resize(X/n*3);
 for(int y=0;y<Y;y+=n){
  int k=0;
  for(int x=0;x<X;x+=n){
   C c{};
   for(int j=0;j<n;j++)for(int i=0;i<n;i++)c=c+color[(y+j)*X+x+i];
   c=c*(1.f/(n*n));
   line[k++]=pack(c.r);line[k++]=pack(c.g);line[k++]=pack(c.b);
  }
  if(fwrite(line.data(),1,line.size(),stdout)!=line.size())abort();
 }
}
#ifndef PLAYER_RASTER
// Sidecars are tightly packed in the same top-down row order as the 2x image.
// The fourth motion channel is lava, independent of transparency.
static void horizon(const char* stem){
 // Paint the sky ramp, original cloud bank and actual distant meshes.
 // The antialiased horizon has its own camera speed. The local cloud
 // geometry is a guide only in the fallback, with moving panes in game.
 for(int pass=0;pass<2;pass++)for(auto& l:layers)if(int((l.flags&11)!=0)==pass &&
     (l.surface==CloudBank||l.surface==Hill))raster(l,true);
 if(stem){
  string name=stem;
  FILE* distant=fopen((name+"Sky.rgb").c_str(),"wb");
  if(!distant || width!=1024 || height!=256)abort();
  for(int y=0;y<128;y++)for(int x=0;x<width;x++){
   C sum{};
   for(int j=0;j<aa;j++)for(int i=0;i<aa;i++)
      sum=sum+color[(y*aa+j)*X+x*aa+i];
   auto c=sum*(1.f/(aa*aa));
   putc(pack(c.r),distant);putc(pack(c.g),distant);putc(pack(c.b),distant);
  }
  if(fclose(distant))abort();
  auto it=find_if(layers.begin(),layers.end(),[](const Layer& l){return l.surface==CloudSheet;});
  if(it==layers.end()||it->tx<0)abort();
  auto& cloud=textures[it->tx];
  FILE* art=fopen((name+"Cloud.rgba").c_str(),"wb");
  if(!art)abort();
  for(int y=0;y<32;y++)for(int x=0;x<64;x++){
   C c=cloud.at((x+.5f)/64,(y+.5f)/32,0,0);
   putc(pack(c.r),art);putc(pack(c.g),art);putc(pack(c.b),art);putc(pack(c.a),art);
  }
  if(fclose(art))abort();
 }
 for(auto& l:layers)if(l.surface==CloudSheet)raster(l);
 fill(depth.begin(),depth.end(),-1e8f);
 fill(surface.begin(),surface.end(),0);
 // The horizon and the clouds are separate moving layers. Exclude
 // blank sky from the older light mask to keep the blue gradient clean.
 if(!masks.empty())fill(masks.begin(),masks.end(),Mask{Still,0});
}
void saveMasks(const char* stem){
 string name=stem;
 FILE *rgba=fopen((name+"Motion@2x.rgba").c_str(),"wb");
 FILE *far=fopen((name+"Far@2x.r8").c_str(),"wb");
 if(!rgba||!far)abort();
 // Keep the fallback opaque. When the second texture is available the sky
 // shows through the actual 4x coverage, including antennae and flags.
 FILE* matted=nullptr;
 if(garden){
  matted=fopen((name+"Land@2x.rgba").c_str(),"wb");
  if(!matted)abort();
 }
 vector<byte8> channels(X*2),depthLine(X/2);
 for(int y=0;y<Y;y+=2){
  for(int x=0;x<X;x+=2){
   int v[5]={},z=0;
   for(int k:{0,1,X,X+1}){
    auto sample=masks[y*X+x+k];
    v[sample.motion]+=255;
    z+=sample.parallax;
   }
   if(matted){
    C sum{};int hits=0;
    for(int k:{0,1,X,X+1}){
     int pos=y*X+x+k;
     if(depth[pos]<-1e6f)continue;
     sum=sum+color[pos];++hits;
    }
    putc(pack(sum.r*.25f),matted);putc(pack(sum.g*.25f),matted);
    putc(pack(sum.b*.25f),matted);putc((hits*255+2)/4,matted);
   }
   int index=x/2;
   for(int i=1;i<=4;i++)channels[index*4+i-1]=byte8((v[i]+2)/4);
   depthLine[index]=byte8((z+2)/4);
  }
  if(fwrite(channels.data(),1,channels.size(),rgba)!=channels.size())abort();
  if(fwrite(depthLine.data(),1,depthLine.size(),far)!=depthLine.size())abort();
 }
 if(fclose(rgba)||fclose(far)||(matted&&fclose(matted)))abort();
}

int main(int argc,char**argv){
 if((argc!=2&&argc!=3)||!(fp=fopen(argv[1],"rb")))return 2;
 world=get<int>();width=get<int>();height=get<int>();X=width*aa;Y=height*aa;
 int nt=get<int>(),nl=get<int>();extra=get<int>();
 if(world==1 && extra>=0 && (extra&(1<<30))){garden=true;extra&=~(1<<30);}
 if(world==1 && extra>65535){projectionInverse=1.f/(extra>>16);extra&=65535;}
 if(world==9 && extra>65535){sky=(extra>>16)-1;extra&=65535;}
 if(sky>=nt || extra>=nt)abort();
 textures.reserve(nt);for(int i=0;i<nt;i++)textures.emplace_back();
 for(int i=0;i<nl;i++)layers.push_back(readLayer());
 if(fgetc(fp)!=EOF)abort();fclose(fp);
 if(argc==3)masks.resize(X*Y,{Still,255});
 surface.resize(X*Y); color.resize(X*Y);depth.resize(X*Y,-1e8f);
 if(world!=9 && !getenv("MAP_NOSHADOW")){
  roof.resize(shadowWidth*shadowHeight,-1e8f);
  for(auto& l:layers)cast(l);
 }
 for(int y=0;y<Y;y++)for(int x=0;x<X;x++)color[y*X+x]=backdrop(float(x)/X,float(y)/Y);
 if(garden)horizon(argc==3?argv[2]:nullptr);
 for(int pass=0;pass<(garden?3:2);pass++){
  if(garden && pass==1)underRoute=color;
  for(const auto& l:layers){
   if(garden && l.surface==CloudSheet)continue;
   int layer=(l.flags&11)?1:0;
   if(garden && layer && l.surface!=Unmarked && l.surface!=Unlit)layer=2;
   if(layer==pass)raster(l);
  }
 }
 if(world!=9)contact();
 if(world==3){
  for(int y=0;y<Y;y++)for(int x=0;x<X;x++){
   float sx=float(x)/aa,sy=float(y)/aa;
   float wave=5*sin(sy*.082f)+3*cos(sy*.124f);
   float fog=1-sat((abs(sx-681.f+wave)-9.f)/36.f);
   fog=fog*fog*(3-2*fog);
   float snow=sat((sy-245.f)/63.f);
   float glow=1-sat(abs(sx-681.f+wave)/60.f);
   C cold=mix(rgb(142,202,246),rgb(249,255,255),.44f+.51f*glow);
   color[y*X+x]=mix(color[y*X+x],cold,max(fog,snow*snow*.85f));
  }
 }
 if(world==6){
  for(int y=Y-117*aa;y<Y;y++)for(int x=0;x<X;x++){
   float sx=float(x)/X, sy=float(y)/Y;
   float q=textures[extra].at(sx*1.95f+.22f,(sy-.9f)*9.f,1,0).r/255;
   float haze=sat((sy-.939f)/.052f+.32f*q);
   C mist=mix(rgb(161,206,248),white,.27f+.7f*q);
   color[y*X+x]=mix(color[y*X+x],mist,haze*haze);
  }
 }
 if(world!=9){
  for(auto &c:color){
   float Y=.22f*c.r+.66f*c.g+.12f*c.b;
   float vibrant=(garden?.006f:.076f)*(1.-sat((max({c.r,c.g,c.b})-min({c.r,c.g,c.b}))/200.f));
   c.r+=vibrant*(c.r-Y); c.g+=vibrant*(c.g-Y); c.b+=vibrant*(c.b-Y);
  }
 }
 if(world==9)starlight();
 if(argc==3)saveMasks(argv[2]);
 save(aa);save(aa/2);
}

#endif

#endif // TWIN_TEXTURE_ONLY
