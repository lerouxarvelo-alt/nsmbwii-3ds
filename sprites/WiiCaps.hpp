#pragma once
namespace wii_caps {
struct Cap {
    unsigned short x,y;
    unsigned char unit,middle,style;
    // d_basesNP.rel 0x1123a4. Three one-way lines with 45 degree
    // shoulder bevels on either side of the flat center.
    int half() const {return (middle+1)*unit;}
    int shoulder() const {return unit+4;}
    bool needed(float camera)const{return x-camera>=-552.f&&x-camera<=552.f;}
};
struct Mesh {
    const char *name,*path;
    unsigned bytes,count;
    int x,y;
};
static constexpr bool enabled(unsigned key,int area,int zone){
    return key==0x105&&!area&&!zone;
}
} // namespace wii_caps
