// A rigid cloud is rendered without the world so its source translation
// can run continuously. Keep antialiased edges in straight alpha.
#define PLAYER_RASTER
#include "../raster.cpp"
int main(int argc, char** argv) {
    if (argc != 2 || !(fp = fopen(argv[1],"rb"))) return 2;
    world=get<int>(); width=get<int>(); height=get<int>();
    X=width*aa; Y=height*aa;
    int nt=get<int>(),nl=get<int>();
    extra=get<int>();
    if((world!=7&&world!=5) || nl<=0 || nt<=0) return 3;
    textures.reserve(nt);
    for(int i=0;i<nt;++i) textures.emplace_back();
    color.resize(X*Y);
    depth.assign(X*Y,-1.e8f);
    for(int i=0;i<nl;++i) raster(readLayer());
    if(fgetc(fp)!=EOF) return 4;
    fclose(fp);
    for(int y=0;y<Y;y+=aa)for(int x=0;x<X;x+=aa){
        C sum{};
        for(int j=0;j<aa;++j)for(int i=0;i<aa;++i)sum=sum+color[(y+j)*X+x+i];
        float factor=sum.a>0 ? 255.f/sum.a : 0.f;
        byte8 pixel[4]={pack(sum.r*factor),pack(sum.g*factor),pack(sum.b*factor),
                        pack(sum.a/(aa*aa))};
        if(fwrite(pixel,1,4,stdout)!=4) return 5;
    }
    return 0;
}
