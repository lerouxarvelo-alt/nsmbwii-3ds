// Offline skeletal renderer. All commands, meshes, textures, bone motion
// and frame lengths are compiled from the user's local demo resources.
#define TWIN_TEXTURE_ONLY
#include "../../scenery/raster.cpp"
#include <string>
#include <cstring>
#include <stdexcept>
#include <limits>
namespace etc1 {
#define main units_main
#include "../../tiles/bake.cpp"
#undef main
}
namespace cinema {
struct V {float x,y,z;};
struct M {
    float r[3][4];
    V apply(V a,bool pos=true)const {
        auto q=[&](unsigned i){return r[i][0]*a.x+r[i][1]*a.y+r[i][2]*a.z+(pos?r[i][3]:0.f);};
        return {q(0),q(1),q(2)};
    }
    M times(const M& b)const{
        M out{};
        for(int j=0;j<3;++j)for(int k=0;k<4;++k){
            for(int a=0;a<3;++a)out.r[j][k]+=r[j][a]*b.r[a][k];
            if(k==3)out.r[j][k]+=r[j][3];
        }
        return out;
    }
};
static const M I={{{1,0,0,0},{0,1,0,0},{0,0,1,0}}};
struct Pose{
    V scale,angle,move;
    M orient()const{
        constexpr float rad=.01745329252f;
        float a=angle.x*rad,b=angle.y*rad,c=angle.z*rad;
        float sa=sin(a),ca=cos(a),sb=sin(b),cb=cos(b),sc=sin(c),cc=cos(c);
        return {{{cc*cb,cc*sb*sa-sc*ca,cc*sb*ca+sc*sa,0},
                 {sc*cb,sc*sb*sa+cc*ca,sc*sb*ca-cc*sa,0},
                 {-sb,cb*sa,cb*ca,0}}};
    }
};
struct Bone {
    int id=get<int>(),parent=get<int>(),flags=get<int>(),size=get<int>();
    M inv=get<M>();
    vector<Pose> poses=many<Pose>(size);
};
struct Blend {int idx;float w;};
struct Mix {int id=get<int>();vector<Blend> src=many<Blend>(get<int>());};
static string label(){
    auto a=many<char>(get<int>());
    return string(a.begin(),a.end());
}
struct Raw {int bone;V pos,normal;float u,v;byte8 col[4];};
static_assert(sizeof(Raw)==40);
struct Tri {int a,b,c;};
struct Key {int time,id;};
enum Material {
    Transparent=1,Field=2,Back=4,Shadow=8,Sky=16,Black=32,Extended=64,
    Person=128,Cloth=256,Bunting=512,Cloud=1024,Pennant=2048,Gift=4096,
    Metal=8192,Eye=16384,Floor=32768,Wall=65536,Landscape=131072,
    Vehicle=262144,Cake=524288,Varnish=1048576,CullBack=2097152,
    Opening=1<<22,Face=1<<23,Textured=1<<24,Gradient=1<<25,Cream=1<<26,Icing=1<<27,MirrorT=1<<28,Airship=1<<29,MirrorS=1<<30
};
struct UV{float u,v;};
struct Batch {
    string material=label();
    int tx=get<int>(),ws=get<int>(),wt=get<int>(),flags=get<int>(),nv=get<int>(),nt=get<int>();
    vector<Key> keys=many<Key>(get<int>());
    int original=tx;
    int extra=-1,diffuse=-1,specular=-1,reflection=-1;
    vector<UV> waves,uv;
    float angle=0,phase=0,cosine=1,sine=0;
    void expressions(int tick,int step){
        tx=original;
        if(!waves.empty()){
            UV pose=waves[min(size_t(tick/step),waves.size()-1)];
            angle=pose.u;phase=pose.v;
            cosine=cos(angle*.01745329252f);sine=sin(angle*.01745329252f);
        }
        for(const auto& k:keys){
            if(k.time>tick)break;
            tx=k.id;
        }
    }
    vector<Raw> vertices=many<Raw>(nv);
    vector<Tri> tris=many<Tri>(nt);
    bool pairedEyes=(flags&Opening)&&material=="mat_player_eye"&&ws==2&&
        any_of(vertices.begin(),vertices.end(),[](const Raw& p){return p.u>1.5f;});
    V color0{},color1{},k0{};
    Batch(){
        if(flags&Extended){
            extra=get<int>();diffuse=get<int>();specular=get<int>();reflection=get<int>();
            waves=many<UV>(get<int>());
            if(extra>=0)uv=many<UV>(nv);
            if(flags&(Gradient|Cream|Icing|Textured)){
                color0=get<V>();color1=get<V>();k0=get<V>();
            }
        }
    }
};
struct Actor {
    int from=get<int>(),to=get<int>(),nb=get<int>();
    string name=label();
    int nj=get<int>(),nm=get<int>();
    vector<Bone> bones=vector<Bone>(nj);
    vector<Mix> blends=vector<Mix>(nm);
    vector<Batch> layers=vector<Batch>(nb);
    array<M,256> placed{},pure{},reverse{};
    bool visible(int t)const{return from<=t&&t<to;}
    void skin(int tick){
        for(auto& b:bones){
            int j=b.id,up=b.parent;
            const auto& p=b.poses[min(tick,b.size-1)];
            auto rot=p.orient();
            const auto& inherit=up<0?I:placed[up];
            const auto& unit=up<0?I:pure[up];

            V origin=inherit.apply(p.move);
            M& q=placed[j];
            // Segment-scale compensation removes the immediate parent's
            // own scale while retaining its ancestors' scale, e.g. the
            // overall enlargement on the ending creature's root joint.
            q=((b.flags&32)?unit:inherit).times(rot);
            q.r[0][3]=origin.x;q.r[1][3]=origin.y;q.r[2][3]=origin.z;
            pure[j]=q;
            for(auto& row:q.r){row[0]*=p.scale.x;row[1]*=p.scale.y;row[2]*=p.scale.z;}
            if(!blends.empty())reverse[j]=q.times(b.inv);
        }
        for(auto& b:blends){
            auto& q=placed[b.id];
            q={};
            for(auto& w:b.src){
                for(int j=0;j<3;++j)for(int k=0;k<4;++k)
                    q.r[j][k]+=reverse[w.idx].r[j][k]*w.w;
            }
        }
    }
};
struct Cue {int tick,type,a,b,c,x,y,z,length;};
struct FramePoint{float x,y,z,u,v,du,dv,gloss,key;C shade;V sun;float vertex;};
struct Camera {
    float x,y,r;
    void set(const Cue& c,int tick) {
        float t=c.length?sat(float(tick-c.tick)/c.length):0.f;
        x=c.a+t*(c.x-c.a);y=c.b+t*(c.y-c.b);r=c.c+t*(c.z-c.c);
    }
};
#include "caption.inc"
// One bit per displayed pixel, packed in ETC1 selector order. This mask
// belongs to the offline renderer. It never enters the handheld stream.
using IrisMask=array<uint16_t,(400/4)*(240/4)>;
struct Film {
    IrisMask irises{};
    Caption caption;
    static constexpr int aa=3,w=400*aa,h=240*aa;
    int step;
    Camera cam;
    vector<Cue> cues;
    vector<Texture> tex;
    vector<Actor> actors;
    vector<float> z=vector<float>(w*h);
    vector<C> px=vector<C>(w*h);
    vector<FramePoint> pv;
    vector<byte8> pixels=vector<byte8>(400*240*3);
    void load(const char* name){
        fp=fopen(name,"rb");
        if(!fp||get<int>()!=0x43494e34)throw runtime_error("Expected a prepared movie scene");
        step=get<int>();
        int nc=get<int>(),nt=get<int>(),na=get<int>();
        cues=many<Cue>(nc);
        tex.resize(nt);actors.resize(na);
        caption.load();
        if(fgetc(fp)!=EOF)throw runtime_error("Unexpected trailing data");
        fclose(fp);fp=nullptr;
    }
#include "materials.inc"
    void triangle(const Batch& l,const FramePoint& a,const FramePoint& b,const FramePoint& c){
        if(min({a.z,b.z,c.z})<=0)return;
        int x0=max(0,(int)ceilf(min({a.x,b.x,c.x})-.5f)),x1=min(w-1,(int)(max({a.x,b.x,c.x})-.5f));
        int y0=max(0,(int)ceilf(min({a.y,b.y,c.y})-.5f)),y1=min(h-1,(int)(max({a.y,b.y,c.y})-.5f));
        if(x1<x0||y1<y0)return;
        float dx=b.x-a.x,dy=b.y-a.y,ex=c.x-a.x,ey=c.y-a.y;
        float area=dx*ey-dy*ex;
        // Front faces appear clockwise after the screen-space Y inversion.
        // Reject opposite-facing copies of the dress and glove polygons.
        if(fabsf(area)<.0001f || ((l.flags&CullBack) && (l.flags&Person) && area<0))return;
        float q=1.f/area;
        dx*=q;dy*=q;ex*=q;ey*=q;
        if((l.flags&Sky)&&!(l.flags&Gradient))return;
        auto* t=l.tx>=0?&tex[l.tx]:nullptr;
        bool receives=sun.enabled&&sun.lit(l.flags);
        for(int y=y0;y<=y1;++y){
            float h1=y+.5f-a.y;
            int line=y*w;
            for(int x=x0;x<=x1;++x){
                float w1=x+.5f-a.x;
                float B=w1*ey-h1*ex,D=h1*dx-w1*dy,A=1.f-B-D;
                if(A<-.000001f||B<-.000001f||D<-.000001f)continue;
                int at=line+x;
                float depth=a.z*A+b.z*B+c.z*D;
                if(depth<=z[at])continue;
                float u=(a.u*A+b.u*B+c.u*D)/depth;
                float v=(a.v*A+b.v*B+c.v*D)/depth;
                C light=a.shade*A+b.shade*B+c.shade*D;
                float du=(a.du*A+b.du*B+c.du*D)/depth;
                float dv=(a.dv*A+b.dv*B+c.dv*D)/depth;
                C col=sample(l,t,u,v,du,dv);
                float alpha=col.a*light.a/(255.f*255.f);
                if(alpha<.02f)continue;
                col=rgb(light.r*col.r/255.f,light.g*col.g/255.f,light.b*col.b/255.f);
                float gloss=a.gloss*A+b.gloss*B+c.gloss*D;
                col=mix(col,rgb(255,253,230),sat(gloss));
                if(l.flags&(Icing|Cream)){
                    float f=sat(a.vertex*A+b.vertex*B+c.vertex*D);
                    auto k=l.color1;
                    if(l.flags&Icing)col=mix(rgb(k.x,k.y,k.z),col,f);
                    else {
                        col.r-=k.x*(1-f);col.g-=k.y*(1-f);col.b-=k.z*(1-f);
                    }
                }
                if((l.flags&Landscape) && (l.flags&Back))col=mix(col,rgb(167,209,246),l.flags&Opening?.12f:.30f);
                if(l.flags&Landscape && !(l.flags&Back)){
                    float fog=sat((1.f/depth-9850.f)/2700.f);
                    if(l.flags&Opening){
                        // The airborne camera sees the same haze over both
                        // hills and the castle. Keep roof reds visible.
                        col=mix(col,rgb(170,204,210),.092f+.175f*fog);
                    }else col=mix(col,rgb(149,209,248),fog*.61f);
                }
                if(l.flags&Airship)col=mix(col,rgb(206,212,194),.156f);
                if(receives){
                    float shade=sun.sample({a.sun.x*A+b.sun.x*B+c.sun.x*D,
                                            a.sun.y*A+b.sun.y*B+c.sun.y*D,
                                            a.sun.z*A+b.sun.z*B+c.sun.z*D});
                    shade*=sat((a.key*A+b.key*B+c.key*D)*1.68f);
                    if(l.flags&Opening)shade*=l.flags&Eye?.18f:l.flags&Face?.40f:.78f;
                    col.r*=1.f-.26f*shade;col.g*=1.f-.24f*shade;col.b*=1.f-.17f*shade;
                }
                if(l.flags&8){alpha*=.32f;col=rgb(41,20,32);}
                if(l.pairedEyes && col.b>col.r+30 && col.b>col.g+8){
                    int x1=x/aa,y1=y/aa;
                    irises[(y1/4)*100+x1/4]|=1u<<((x1%4)*4+y1%4);
                }
                px[at]=alpha>=.999f?col:mix(px[at],col,alpha);
                if(alpha>.55f)z[at]=depth;
            }
        }
    }
#include "effects.inc"
    void render(int t){
        for(auto& cue:cues)if(cue.type==2&&cue.tick<=t)cam.set(cue,t);
        shake(t);
        irises.fill(0);
        fill(z.begin(),z.end(),0.f);
        for(int row=0;row<h;++row){
            C bg=mix(rgb(28,143,248),rgb(166,240,251),sat(float(row)/(h*.95f)));
            fill(px.begin()+row*w,px.begin()+(row+1)*w,bg);
        }
        for(auto& a:actors)if(a.visible(t))a.skin((t-a.from)/step);
        sun.begin(actors,cam,t);
        for(int pass:{0,1,2,3}){
          if(pass==2)shadows(t);
          for(auto& a:actors)if(a.visible(t)){
            for(auto& l:a.layers) {
                int order=l.flags&4?0:l.flags&1?3:l.flags&2?1:2;
                if(order!=pass)continue;
                l.expressions(t-a.from,step);
                pv.resize(l.nv);
                for(int j=0;j<l.nv;++j){
                    auto& p=l.vertices[j];
                    pv[j]=project(p,a.placed[p.bone],l,j);
                }
                for(auto& s:l.tris)triangle(l,pv[s.a],pv[s.b],pv[s.c]);
            }
        }
        }
        effects(t);
        caption.draw(px,w,h,t);
        for(int y=0,k=0;y<h;y+=aa)for(int x=0;x<w;x+=aa){
            C p{};
            for(int v=0;v<aa;++v)for(int u=0;u<aa;++u)p=p+px[(y+v)*w+x+u];
            for(float q:{p.r,p.g,p.b})pixels[k++]=(byte8)clamp(q/(aa*aa)+.5f,0.f,255.f);
        }
    }
    void ppm(const string& dir,int tick)const{
        string dst=dir+"/shot"+to_string(tick)+".ppm";
        FILE* f=fopen(dst.c_str(),"wb");
        if(!f)throw runtime_error("Cannot open preview file");
        fprintf(f,"P6\n400 240\n255\n");
        fwrite(pixels.data(),1,pixels.size(),f);
        fclose(f);
    }
};

// The GPU consumes 8x8 ETC1 tiles in row order. Only changed tiles are
// carried over the card bus. A run is (start, count) followed by 32 bytes
// per tile. The movie's texture never contains executable code.
#include "movie_etc.inc"
struct Encoder {
    FilmBlocks blocks;
    const int ticks,frames;
    struct Tile{uint8_t src[8*8*3],dst[32];};
    Tile old[31*51]{};
    vector<uint32_t> index;
    FILE* movie;
    int previous=-1;
    Encoder(const string& out,int n):ticks(n),frames(n/2){
        if(n<2||n>4000||n%2)throw runtime_error("Bad clip length");
        movie=fopen(out.c_str(),"wb");
        if(!movie)throw runtime_error("Cannot open movie for output");
        index.resize(4+frames+1);
        index[0]=0x4d435457;index[1]=1;index[2]=frames;index[3]=ticks;
        fwrite(index.data(),sizeof(uint32_t),index.size(),movie);
    }
    void frame(int tick,const vector<byte8>& pixels,const IrisMask& irises) {
        vector<uint8_t> data;
        int last=-2,run=0;
        for(int y=0;y<31;++y)for(int x=0;x<51;++x){
            int index=y*64+x;
            auto& o=old[y*51+x];
            uint8_t tile[8*8*3];
            int error=0,peak=0;
            for(int j=0;j<8;++j){
                for(int i=0;i<8;++i){
                    auto* p=&pixels[(min(239,y*8+j)*400+min(399,x*8+i))*3];
                    int k=(j*8+i)*3;
                    for(int c=0;c<3;++c){
                        tile[k+c]=p[c];
                        int delta=abs(int(p[c])-o.src[k+c]);
                        error+=delta;peak=max(peak,delta);
                    }
                }
            }
            bool full=(tick%120)==0;
            // A moving edge can leave a single dark texel in a large
            // area of sky even while the average error remains small.
            if(!full&&error<225&&peak<=6)continue;
            memcpy(o.src,tile,sizeof(tile));
            uint8_t block[32];
            for(int i=0;i<4;++i){
                int bx=x*2+(i&1),by=y*2+(i>>1);
                unsigned mask=bx<100&&by<60?irises[by*100+bx]:0;
                blocks.block(block+i*8,tile+12*(i&1)+96*(i>>1),mask);
            }
            if(!full&&!memcmp(o.dst,block,32))continue;
            memcpy(o.dst,block,32);
            if(index!=last+1){
                run=(int)data.size();
                data.push_back(index&255);data.push_back(index>>8);
                data.push_back(0);data.push_back(0);
            }
            ++data[run+2];
            last=index;
            data.insert(data.end(),block,block+32);
        }
        if(data.size()>57344||tick/2!=previous+1)
            throw runtime_error("Invalid movie block");
        index[4+tick/2]=static_cast<uint32_t>(ftell(movie));
        if(!data.empty()&&fwrite(data.data(),1,data.size(),movie)!=data.size())
            throw runtime_error("Incomplete movie output");
        previous=tick/2;
    }
    void finish(){
        if(previous!=frames-1)throw runtime_error("Not all frames reached the encoder");
        index.back()=static_cast<uint32_t>(ftell(movie));
        rewind(movie);
        if(fwrite(index.data(),sizeof(uint32_t),index.size(),movie)!=index.size()||fclose(movie))
            throw runtime_error("Cannot commit movie index");
        printf("%u frames, %u bytes\n",frames,index.back());
    }
};
} // namespace cinema

int main(int argc,char** argv){
    if(argc<4)return 2;
    cinema::Film movie;
    movie.load(argv[1]);
    if(!strcmp(argv[3],"--encode")){
        if(argc!=5)return 2;
        cinema::Encoder out(string(argv[2]),atoi(argv[4]));
        for(int t=0;t<out.ticks;t+=2){
            movie.render(t);
            out.frame(t,movie.pixels,movie.irises);
            if(t%300==0){printf("Movie %d/%d\n",t,out.ticks);fflush(stdout);}
        }
        out.finish();
        return 0;
    }
    for(int i=3;i<argc;++i){
        int t=atoi(argv[i]);
        movie.render(t);
        movie.ppm(argv[2],t);
    }
}
