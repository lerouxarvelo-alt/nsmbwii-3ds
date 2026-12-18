// Reuse the handheld packet reader on the host, including its fixed limits.
#include "MovieStream.hpp"
#include <cstdio>
#include <stdexcept>
#include <cstdint>
#include <algorithm>
#include <vector>
#include <cstring>
using namespace scene_stream;

static void require(bool ok) {
    if(!ok)throw std::runtime_error("Invalid cinematic packet or ETC1 differential block");
}

static void verify(const char* name,int ticks){
    std::FILE* f=std::fopen(name,"rb");
    if(!f)throw std::runtime_error("Missing cinematic stream");
    std::fseek(f,0,SEEK_END);
    long bytes=std::ftell(f);
    std::rewind(f);
    require(bytes>0&&bytes%4==0&&bytes<130000000);
    std::vector<Word> data(bytes/4);
    require(std::fread(data.data(),sizeof(Word),data.size(),f)==data.size());
    std::fclose(f);
    Directory dir{};
    require(bytes>=int(sizeof(dir)));
    std::memcpy(&dir,data.data(),sizeof(dir));
    require(dir.valid(bytes)&&dir.duration==unsigned(ticks));
    Word surface[textureBytes/4]{};
    unsigned maxPacket=0,differential=0,independent=0;
    for(unsigned i=0;i<dir.count;++i){
        unsigned n=dir.offset[i+1]-dir.offset[i];
        auto* p=&data[0]+dir.offset[i]/4;
        require(unpack(p,n,surface));
        maxPacket=std::max(maxPacket,n);
        unsigned count=0;
        for(unsigned j=0;j<n/4;){
            unsigned cmd=p[j++],at=cmd&65535,num=cmd>>16;
            require(at%64+num<=51&&at/64<31);
            count+=num;
            for(unsigned end=j+8*num;j<end;j+=2){
                Word high=p[j+1];
                if(!(high&2)){++independent;continue;}
                ++differential;
                for(unsigned shift:{24,16,8}){
                    int channel=(high>>shift)&255;
                    int base=(channel>>3)+(channel&3)-(channel&4);
                    require(0<=base&&base<32);
                }
            }
        }
        if(i%60==0)require(count==51*31);
    }
    require(differential&&independent);
    std::printf("%s: %u frames, %u peak packet bytes, %u differential and %u independent blocks\n",
                name,dir.count,maxPacket,differential,independent);
}

int main(int argc,char** argv){
    if(argc!=2&&argc!=4)return 2;
    verify(argv[1],3400);
    if(argc==2)return 0;
    verify(argv[2],3972);
    verify(argv[3],1940);
    return 0;
}
