#pragma once
// The detached coin keeps its native collection and animation. The Wii
// coin state supplies launch speed, gravity, bounces and expiry.
namespace wii_crystal_pow {
struct Drop {
    unsigned tick;
    int id,turn;
    unsigned short life;
    unsigned char bounces;
    float x,y,vx,vy,kick;

    void launch(int key,float px,float py,int rotation,unsigned seed) {
        *this={};
        id=key;
        x=px;
        y=py;
        turn=rotation;
        life=660;
        vy=.8f;
        // Keep the Wii distribution without changing Gold's random stream.
        seed^=seed<<13;
        seed^=seed>>17;
        seed^=seed<<5;
        kick=(seed&1 ? -.35f:.35f)*(1.f+float((seed>>8)&65535)*(.31f/(.35f*65536)));
        tick=~0u;
    }
    bool shown() const {
        return life && (life>=180 || (((179-life)/5)&1)==0);
    }
    void gravity() {
        vy-=.1f;
        if(vy< -4.f)vy=-4.f;
    }
    void land() {
        if(!bounces){vx=kick;vy=2.f;}
        else if(bounces==1){vx*=.5f;vy=1.f;}
        else {vx=vy=0.f;}
        if(bounces<3)++bounces;
    }
    void finish() {
        if(bounces) {
            if(turn>1024)turn-=1024;
            else if(turn< -1024)turn+=1024;
            else turn=0;
        }
        if(life)--life;
    }
};
} // namespace wii_crystal_pow
