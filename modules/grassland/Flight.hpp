#pragma once
// Coordinates are in the island's native units until the final projection.
// Keep camera motion, propeller time, the hull's heave and its orbit independent.
namespace fleet_motion {
static bool sendoff;
struct Flight {
    float x,y,z;
    unsigned yaw;
    bool near,visible;
};
inline float wave(unsigned a){
    // Interpolate a quarter wave. Error < 0.06 map pixel at radius 153.
    static constexpr unsigned short s[]={
        0,3212,6393,9512,12540,15447,18205,20788,23170,25330,27246,
        28899,30274,31357,32138,32610,32768
    };
    unsigned at=a&16383;
    if(a&16384)at=16384-at;
    unsigned i=at>>10;
    int v=s[i];
    if(i<16)v+=((s[i+1]-v)*int(at&1023)+512)>>10;
    return (a&32768?-v:v)*(1.f/32768.f);
}
inline float heave(unsigned frame){
    // cobKoopaShipFloat, two keys per tick, maximum ten units above rest.
    const unsigned k=frame%120;
    const float t=float(k<60?k:120-k)/60.f;
    return t*t*(3-2*t)*10.f;
}
inline Flight pose(unsigned clock,bool taken,bool leave){
    const float bob=heave(clock);
    if(!taken){
        unsigned yaw=(clock*154u)&65535;
        return {2340.f-153.f*wave(yaw+16384),242.5f+bob,
                -270.f+153.f*wave(yaw),yaw,yaw<32768,true};
    }
    if(!leave||clock>=256)return {};
    // First clear on this file. Hold for ten ticks, rise for ninety, then
    // build speed on the eastbound run. No replay on loading a saved game.
    const float rise=clock<10?0.f:clock>=100?1.f:(clock-10)/90.f;
    const float travel=clock<=100?0.f:float(clock>250?150:clock-100);
    return {2340.f+.05f*travel*(travel+3),159.5f+83.f*rise+.5f*travel+bob,
            -117.f,16384,true,true};
}
}
