// Reduce the projected masks into 2x2 map-unit cells. Phase is computed in
// world space once. The console only needs two byte lookups and a blend.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
using byte=std::uint8_t;
int main(int argc,char** args){
    if(argc!=4)return 1;
    int world=std::atoi(args[1]),width=std::atoi(args[2]),height=std::atoi(args[3]);
    if(width<8||height<8||(width%8)||(height%8)||width>512||height>512||world<1||world>9)return 2;
    size_t total=width*height*16;
    std::vector<byte> motion(total*4),far(total);
    if(fread(motion.data(),1,motion.size(),stdin)!=motion.size()||
       fread(far.data(),1,far.size(),stdin)!=far.size())return 3;
    auto phase=[](double v){return byte(int(std::lround(v))&255);};
    for(int y=0;y<height;++y)for(int x=0;x<width;++x){
        int weight[5]={};
        for(int i=0;i<4;++i)for(int j=0;j<4;++j){
            int q=(y*4+i)*width*4+x*4+j;
            for(int c=0;c<4;++c)weight[c]+=motion[4*q+c];
            weight[4]+=far[q];
        }
        int id=std::max_element(weight,weight+4)-weight;
        if(weight[id]<64&&weight[4]>768)id=4;
        int level=(weight[id]+8)>>4;
        double a=0,b=0;
        if(level>=12){
            double px=x+4*std::sin(y*.127+x*.03),py=y+1.2*std::cos(x*.181+y*.11);
            switch(id){
                case 0: // crossed capillary waves, stretched along the shoreline
                    a=px*6+py*57+24*std::sin(px*.13+py*.65);
                    b=px*17-py*39+31*std::cos(px*.062-py*.44);
                    break;
                case 1: // a succession of gusts crosses the treetops
                    a=x*5+y*3+17*std::sin(x*.21-y*.22);
                    b=x*11-y*8+32*std::sin(y*.34)+7*std::sin(x*2.0);
                    break;
                case 2:
                    a=px*3+py*5+30*std::cos(px*.044);
                    b=px*6-py*2+32*std::sin(py*.123);
                    break;
                case 3: // warm light crawls along the lava ridges
                    a=px*11+py*26+45*std::cos(px*.15);
                    b=px*9-py*17+40*std::sin(py*.4+px*.067);
                    break;
                case 4: // atmospheric shade at the back of the projection
                    a=x*2+y*2+16*std::sin(y*.17);
                    b=x*5-y*3;
            }
        }
        byte cell[4]={byte(level>=12?id+1:0),byte(level),phase(a),phase(b)};
        if(fwrite(cell,1,4,stdout)!=4)return 4;
    }
    return 0;
}
