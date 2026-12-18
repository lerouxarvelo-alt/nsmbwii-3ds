// Host renderer for moving props. Render isolated transparent sprites from
// the posed Wii meshes. Each object keeps an independent depth buffer.
#define TWIN_TEXTURE_ONLY
#include "../raster.cpp"
#include <stdexcept>
namespace {
constexpr int S=64,aa=6,N=S*aa;
enum Material { Body, Eye, Metal, Silk, Hole, Flame, Pupil, Trail, Decal, Spout };
struct Record {float x,y,z,nx,ny,nz,u,v;byte8 r,g,b,a;};
struct Vertex {float x,y,z,u,v;C lit;float sheen;};
struct Drawing {
    vector<Texture> tex;
    vector<C> px=vector<C>(N*N);
    vector<float> z=vector<float>(N*N);
    vector<Vertex> projected;
    Drawing():tex(get<int>()){}
    void layer(){
        int id=get<int>(),ws=get<int>(),wt=get<int>(),mat=get<int>();
        int nv=get<int>(),nt=get<int>();
        float scale=get<float>(),ox=get<float>(),oy=get<float>(),angle=get<float>()*.01745329252f;
        float co=cosf(angle),si=sinf(angle);
        const auto& sampler=tex.at(id);
        auto data=many<Record>(nv);
        projected.resize(nv);
        for(int j=0;j<nv;++j){
            auto& a=data[j];
            float x=a.x*scale+ox,y=(si*a.z-co*a.y)*scale+oy;
            float inv=1.f/sqrtf(max(.00001f,a.nx*a.nx+a.ny*a.ny+a.nz*a.nz));
            float nx=a.nx*inv,ny=a.ny*inv,nz=a.nz*inv;
            float face=si*ny+co*nz;
            if(mat==Silk&&face<0){nx=-nx;ny=-ny;nz=-nz;face=-face;}
            float light=sat(-.44f*nx+.73f*ny+.53f*nz);
            float fill=sat(.8f*nx+.14f*ny+.59f*nz);
            float sky=sat(.5f*ny+.5f);
            float rim=1-sat(face);
            float shine=sat(-.26f*nx+.47f*ny+.842f*nz);
            shine*=shine;shine*=shine;shine*=shine;shine*=shine;
            float gloss=shine*(mat==Metal?.50f:.095f)+rim*rim*sky*(mat==Metal?.38f:.19f);
            C tint=rgb(.51f+.16f*sky+.72f*light+.13f*fill,
                       .48f+.20f*sky+.68f*light+.17f*fill,
                       .59f+.27f*sky+.53f*light+.19f*fill);
            if(mat==Eye||mat==Pupil||mat==Flame){tint=rgb(1.08f,1.06f,1.04f);gloss=0;}
            if(mat==Silk){
                float fold=.5f+.5f*nx;
                tint=rgb(.53f+.56f*fold+.22f*light,.60f+.49f*fold+.22f*light,.83f+.38f*fold+.15f*light);
            }
            C vc=rgb(tint.r*a.r,tint.g*a.g,tint.b*a.b,a.a);
            projected[j]={x*aa,y*aa,co*a.z+si*a.y,a.u,a.v,vc,gloss};
        }
        auto list=many<array<unsigned,3>>(nt);
        for(auto ids:list){
            const auto& a=projected.at(ids[0]);
            const auto& b=projected.at(ids[1]);
            const auto& c=projected.at(ids[2]);
            int x0=max(0,int(min({a.x,b.x,c.x}))), x1=min(N-1,int(max({a.x,b.x,c.x})));
            int y0=max(0,int(min({a.y,b.y,c.y}))), y1=min(N-1,int(max({a.y,b.y,c.y})));
            if(x0>x1||y0>y1)continue;
            float dx=b.x-a.x,dy=b.y-a.y,ex=c.x-a.x,ey=c.y-a.y;
            float area=dx*ey-dy*ex;
            if(fabsf(area)<.00001f)continue;
            float q=1.f/area;
            for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){
                float u=x+.5f-a.x,v=y+.5f-a.y;
                float B=(u*ey-v*ex)*q,D=(v*dx-u*dy)*q,A=1-B-D;
                if(min(A,min(B,D))<-.000001f)continue;
                int k=y*N+x;
                float depth=A*a.z+B*b.z+D*c.z;
                if(depth<z[k]-.0001f)continue;
                C tint=a.lit*A+b.lit*B+c.lit*D;
                C t=sampler.at(A*a.u+B*b.u+D*c.u,A*a.v+B*b.v+D*c.v,ws,wt);
                float opacity=mat==Decal||mat==Trail?t.a*tint.a/65025.f:1;
                if(opacity<.02f)continue;
                C col=rgb(t.r*tint.r/255.f,t.g*tint.g/255.f,t.b*tint.b/255.f);
                if(mat==Pupil)col=rgb(32,12,6);
                if(mat==Hole)col=rgb(66,30,19);
                if(mat==Spout)col=mix(col,rgb(233,116,14),.22f);
                if(mat==Trail)col=mix(rgb(240,36,3),rgb(255,239,60),t.r/255.f);
                if(mat==Metal)col=mix(col,rgb(73,98,138),.105f);
                float gloss=A*a.sheen+B*b.sheen+D*c.sheen;
                col=mix(col,rgb(253,249,220),sat(gloss));
                C old=px[k];
                px[k]=old*(1.f-opacity)+col*opacity;
                if(opacity>=.5f)z[k]=depth;
            }
        }
    }
    void frame(int step){
        fill(px.begin(),px.end(),C{});
        fill(z.begin(),z.end(),-1e10f);
        int n=get<int>();
        float width=get<float>(),x0=get<float>(),y0=get<float>(),height=get<float>();
        for(int i=0;i<n;++i)layer();
        // The thin cool rim prevents white gloves and teeth disappearing
        // on snowy or otherwise bright terrain. Shadows stay in the crop.
        const auto filled=px;
        vector<byte8> output;
        output.reserve((N/step)*(N/step)*4);
        auto emit=[&](float x){output.push_back(byte8(clamp(x+.5f,0.f,255.f)));};
        for(int y=0;y<N;y+=step)for(int x=0;x<N;x+=step){
            C col{};
            for(int i=0;i<step;++i)for(int j=0;j<step;++j){
                int dx=x+j,dy=y+i,k=dy*N+dx;
                C c=px[k];
                if(!c.a&&dx>=3&&dx<N-3&&dy>=3&&dy<N-3){
                    for(int v=-2;v<=2&&!c.a;v++)for(int u=-2;u<=2;u++){
                        if(u*u+v*v>5||filled[k+v*N+u].a<150)continue;
                        c=rgb(16,12,30,199)*.78f;c.a=199;break;
                    }
                }
                if(!c.a&&width>0){
                    float a=((dx+.5f)/aa-x0)/width,b=((dy+.5f)/aa-y0)/height;
                    float shade=sat(1-a*a-b*b);
                    c=rgb(25,12,46)*(.48f*shade*shade);
                }
                col=col+c;
            }
            float scale=col.a>0?255.f/col.a:0;
            auto gamma=[&](float c){return 255.f*powf(sat(c*scale/255.f),.89f);};
            emit(gamma(col.r));emit(gamma(col.g));emit(gamma(col.b));
            emit(col.a/(step*step));
        }
        if(fwrite(output.data(),1,output.size(),stdout)!=output.size())abort();
    }
};
}
int main(int argc,char** argv){
    const int step=argc==2&&string(argv[1])=="--2x"?aa/2:aa;
    fp=stdin;
    Drawing model;
    int frames=get<int>();
    for(int i=0;i<frames;++i)model.frame(step);
    if(fgetc(fp)!=EOF)return 2;
    return 0;
}
