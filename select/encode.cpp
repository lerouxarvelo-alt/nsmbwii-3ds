// Same ETC1 fitter as course units. Read premultiplied RGBA, tile in layout
// texture order, and include the separated alpha nibbles only when needed.
#define main tile_main
#include "../tiles/bake.cpp"
#undef main
static byte raw[1024*1024*4];
int main(int argc,char** argv) {
    if(argc!=4)return 1;
    int w=atoi(argv[1]),h=atoi(argv[2]),alpha=atoi(argv[3]);
    if(w<1||h<1||w>1024||h>1024)return 2;
    if(fread(raw,1,w*h*4,stdin)!=(unsigned)(w*h*4))return 3;
    int W=8,H=8;
    while(W<w)W*=2;
    while(H<h)H*=2;
    for(int y=0;y<H;y+=8)for(int x=0;x<W;x+=8){
        for(int dy=0;dy<8;++dy)for(int dx=0;dx<8;++dx){
            const byte* q=raw+(bound(y+dy,h-1)*w+bound(x+dx,w-1))*4;
            int a=q[3];
            auto color=[&](int n){return a?bound((255*q[n]+a/2)/a,255):0;};
            target[dy*512+dx]={color(0),color(1),color(2),alpha?(a+8)/17:15};
        }
        for(int dy=0;dy<8;dy+=4)for(int dx=0;dx<8;dx+=4){
            byte block[16]={};encode(block,dx,dy);
            if(fwrite(block+(alpha?0:8),1,alpha?16:8,stdout)!=(alpha?16u:8u))return 4;
        }
    }
    return 0;
}
