#pragma once
// Side rooms retain their road connection after a completed visit. The
// temporary house at Start uses a different save field, even when both
// doors open the same interior. Never persist an animation or a new bit.
namespace village {
static bool permanentStop(int w,int id){return w==1 && id>=27 && id<=29;}
static bool used(const Record& r,int w,int id){
    return permanentStop(w,id) && (r.flags[0][id]&(Normal|Alternate));
}
static void continueGame(Record& r,int w){
    if(w==1)for(unsigned i=27;i<=29;++i)r.flags[0][i]&=~(Normal|Alternate);
}
struct Departure {
    int location,kind;
    void begin(int w,int id,bool bonus,int color){
        *this={};
        if(w!=1)return;
        if(bonus){
            if(color>0&&color<4)kind=color;
        }else if(permanentStop(w,id)){
            location=id;
            kind=id==28?3:1;
        }
    }
    // Once the return iris clears, play cobKinokoAppear backward from
    // frame 29. Its zero pose is empty. A reload has no departure event.
    int tick(int frame)const{return kind?frame-45:100;}
    int pose(int frame)const{
        int t=tick(frame);
        return t<0?30:t<30?29-t:0;
    }
};
static Departure leaving;
}
