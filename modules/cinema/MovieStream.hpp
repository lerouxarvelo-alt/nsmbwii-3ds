#pragma once
// An I/O-independent decoder for a tiled RGB ETC1 texture. One command
// contains a tile offset and a count. Playback only writes inside the
// current texture and never treats a file-supplied number as an address.
namespace scene_stream {
using Word=unsigned int;
enum : unsigned { capacity=2000, step=2, packetBytes=57344, textureBytes=65536 };
struct Directory {
    Word magic,version,count,duration,offset[capacity+1];
    static unsigned size(unsigned count){return (5+count)*sizeof(Word);}
    bool valid(unsigned bytes)const{
        if(magic!=0x4d435457||version!=1||!count||count>capacity||duration!=count*step||
           offset[0]!=size(count)||offset[count]!=bytes||offset[1]==offset[0])return false;
        for(unsigned i=1;i<=count;++i)
            if(offset[i]<offset[i-1]||(offset[i]&3)||offset[i]-offset[i-1]>packetBytes)return false;
        return true;
    }
};
static_assert(sizeof(Word)==4&&sizeof(Directory)==8020,"Scene index size");
static bool unpack(const Word* packet,unsigned bytes,Word* surface){
    if(!surface||!packet||bytes>packetBytes||(bytes&3))return false;
    unsigned i=0,last=0;
    while(i<bytes/4){
        unsigned command=packet[i++],at=command&65535,n=command>>16;
        if(at<last||at>=2048||!n||n>64-(at&63)||n*8>bytes/4-i)return false;
        last=at+n;
        auto* dst=surface+8*at;
        for(unsigned j=0;j<n*8;++j)dst[j]=packet[i+j];
        i+=8*n;
    }
    return true;
}
}
