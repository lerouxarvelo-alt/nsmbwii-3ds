// Reuse the map renderer's texture loader and triangle pipeline for a transparent atlas.
#define PLAYER_RASTER
#define AVATAR_LIGHT
static bool portrait=false;
#include "../raster.cpp"
#include "effects.hpp"

static void saveAlpha(int n){
    vector<byte8> row(X/n*4);
    for(int y=0; y<Y; y+=n){
        int k=0;
        for(int x=0; x<X; x+=n){
            C c{};
            for(int j=0; j<n; ++j) for(int i=0; i<n; ++i)
                c=c+color[(y+j)*X+x+i];
            float r=c.a>0 ? 255.f/c.a : 0.f;
            row[k++]=pack(c.r*r);
            row[k++]=pack(c.g*r);
            row[k++]=pack(c.b*r);
            row[k++]=pack(c.a/(n*n));
        }
        if(fwrite(row.data(),1,row.size(),stdout)!=row.size())abort();
    }
}

int main(int argc,char** argv){
    portrait=argc==2 && std::string(argv[1])=="portrait";
    fp=stdin;
    world=0;
    width=height=(argc>1 && atoi(argv[1])==128 ? 128 : 256);
    X=width*aa; Y=height*aa;
    extra=-1;
    color.resize(X*Y);
    depth.assign(X*Y,-1.e8f);
    int nt=get<int>(),nl=get<int>();
    for(int i=0;i<nt;i++)textures.emplace_back();
    for(int i=0;i<nl;i++)raster(readLayer());
    // A narrow dark rim keeps shoes and gloves legible against pale grass.
    auto filled=color;
    for(int y=2;y<Y-2;y++)for(int x=2;x<X-2;x++){
        int k=y*X+x;
        if(filled[k].a)continue;
        for(int j=-2;j<=2;j++)for(int i=-2;i<=2;i++){
            if(i*i+j*j>4||!filled[k+j*X+i].a)continue;
            color[k]=portrait?rgb(28,13,26,229):rgb(13,8,20,205);
        }
    }
    if(argc>2 && width==128)for(int i=0;i<4;i++)atmosphere::effect(atoi(argv[2]),i);
    saveAlpha(aa);
    saveAlpha(aa/2);
    return 0;
}
