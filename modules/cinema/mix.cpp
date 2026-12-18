// Offline 32 kHz stereo mixer for local resources. This program runs on
// the build host, never on the handheld. Input and output use LE integers.
#include <cstdint>
#include <cstdio>
#include <array>
#include <string>
#include <vector>
#include <cmath>
#include <stdexcept>
#include <algorithm>
using namespace std;
namespace score {
using u8=uint8_t;
using i16=int16_t;
constexpr int rate=32000,blockN=14336;
FILE* file;
template<typename T> T take(){
    T v;
    if(fread(&v,sizeof(v),1,file)!=1)throw runtime_error("Incomplete cue");
    return v;
}
template<typename T> vector<T> take(int n){
    if(n<0||n>20000000)throw runtime_error("Unreasonable record length");
    vector<T> a(n);
    if(n&&fread(a.data(),sizeof(T),n,file)!=size_t(n))throw runtime_error("Incomplete score");
    return a;
}
int limit(int x){return clamp(x,-32768,32767);}
struct Sample {
    int hz=take<int>(),loop=take<int>(),start=take<int>(),n=take<int>();
    vector<i16> data;
    Sample(){
        int hdr=take<int>(),size=take<int>();
        if(hz<=0||n<1||n>4000000||start<0||start>=n)throw runtime_error("Invalid sample length");
        if(!hdr){
            if(size!=n*2)throw runtime_error("Invalid PCM");
            data=take<i16>(n);
            return;
        }
        auto param=take<i16>(hdr/2);
        if(param.size()!=22)throw runtime_error("Invalid DSP header");
        auto src=take<u8>(size);
        int a=param[17],b=param[18];
        data.resize(n);
        for(int i=0;i<n;){
            int off=i/14*8,p=src.at(off),h=(p>>4)*2;
            if(h>=16)throw runtime_error("Invalid DSP coefficients");
            int u=param[h],v=param[h+1],scale=1<<(p&15);
            for(int j=0;j<14&&i<n;++j){
                int z=src.at(off+1+j/2);
                int q=((j&1?z&15:z>>4)^8)-8;
                int y=limit(q*scale+((a*u+b*v+1024)>>11));
                data[i++]=y;b=a;a=y;
            }
        }
    }
};
struct Ctrl {float time,gain,pan,tune;};
struct Note {
    int id=take<int>();
    float t=take<float>(),len=take<float>(),ratio=take<float>(),velocity=take<float>();
    float gain=take<float>(),pan=take<float>();
    array<u8,4> env=take<array<u8,4>>();
    vector<Ctrl> moves=take<Ctrl>(take<int>());
};
struct Frame {float a{},b{};};
float linear(float a,float b,float f){return a+f*(b-a);}
static float fall(int n){
    float step=n==127?65535.f:n==126?15360.f:n<50?n*2.f+1.f:7680.f/(126-n);
    return min(8.f,724.f/step*.00533f);
}
void render(const Note& n,const Sample& s,vector<Frame>& out){
    int at=int(lround(n.t*rate));
    int maxn=int(out.size())-at;
    if(at<0||maxn<=0||n.moves.empty())throw runtime_error("Cue outside movie");
    float attack=n.env[0]>124?0:.012f*powf((127-n.env[0])/15.f,1.55f);
    float sustain=powf(n.env[2]/127.f,1.65f);
    float decay=fall(n.env[1]);
    float release=max(.0035f,fall(n.env[3]));
    float factor=n.gain*n.velocity;
    float step=n.ratio*s.hz/rate;
    double pos=0;
    bool repeat=s.loop&&n.len>.00001f;
    if(n.len>.00001f)maxn=min(maxn,int(rate*(n.len+release)));
    int count=int(n.moves.size());
    int next=1;
    float l=0,r=0;
    for(int i=0;i<maxn;++i){
        if(pos>=s.n){
            if(!repeat)break;
            pos=s.start+fmod(pos-s.start,s.n-s.start);
        }
        float t=i/float(rate),time=t+n.t;
        while(next<count&&n.moves[next].time<=time)++next;
        auto& a=n.moves[next-1];
        auto& b=n.moves[next<count?next:next-1];
        float f=a.time<b.time?clamp((time-a.time)/(b.time-a.time),0.f,1.f):0;
        float pan=clamp(n.pan+linear(a.pan,b.pan,f),-1.f,1.f);
        float gain=linear(a.gain,b.gain,f);
        float pitch=linear(a.tune,b.tune,f);
        int x=int(pos);
        int y=x+1<s.n?x+1:repeat?s.start:x;
        float sample=linear(s.data[x],s.data[y],float(pos-x));
        pos+=step*exp2f(pitch/12.f);
        float env=t<attack?t/attack:linear(sustain,1.f,expf(-4.f*(t-attack)/decay));
        if(n.len>.00001f&&t>n.len)env*=powf(max(0.f,1.f-(t-n.len)/release),3.f);
        float amp=env*factor*gain;
        float lp=sqrtf(.5f*(1.f-pan))*amp,rp=sqrtf(.5f*(1.f+pan))*amp;
        if(!i){l=lp;r=rp;}
        l+=.04f*(lp-l);r+=.04f*(rp-r);
        out[at+i].a+=sample*l;out[at+i].b+=sample*r;
    }
}

struct Pack {
    // Include short transients, several low-pass poles and sharp sustained tones.
    i16 co[23]={0,0,1680,0,2048,0,2840,-976,3584,-1638,3900,-1890,2390,-1320,1240,-680};
    int a=0,b=0;
    double noise=0,signal=0;
    array<u8,8> packet(const i16* p,int count){
        array<u8,8> best{};
        double loss=1e30;
        int ba=a,bb=b;
        for(int k=0;k<8;++k){
            int c=co[2*k],d=co[2*k+1];
            int x=a,y=b,m=0;
            for(int i=0;i<count;++i){
                int diff=p[i]-((x*c+y*d+1024)>>11);
                m=max(m,abs(diff));y=x;x=p[i];
            }
            int pow=0;
            while(pow<12&&(7<<pow)<m)++pow;
            for(int scale=max(0,pow-1);scale<=min(12,pow+1);++scale){
                int h=1<<scale;
                array<u8,8> buf{};buf[0]=u8((k<<4)+scale);
                double error=0;
                int u=a,v=b;
                for(int i=0;i<count;++i){
                    int est=(u*c+v*d+1024)>>11;
                    int diff=p[i]-est;
                    int q=clamp((diff+(diff<0?-h/2:h/2))/h,-8,7);
                    v=u;u=limit(q*h+est);
                    double z=double(p[i])-u;
                    error+=z*z;
                    if(error>=loss)break;
                    buf[1+i/2]|=(q&15)<<((1-(i&1))*4);
                }
                if(error<loss){best=buf;ba=u;bb=v;loss=error;}
            }
        }
        a=ba;b=bb;noise+=loss;
        for(int i=0;i<count;++i)signal+=double(p[i])*p[i];
        return best;
    }
};
void write(const vector<Frame>& mix,const char* target){
    vector<u8> data;
    int size=int(mix.size());
    Pack channel[2];
    vector<i16> seek;
    for(int offset=0;offset<size;offset+=blockN){
        int n=min(size-offset,blockN);
        for(int c=0;c<2;++c){
            auto& state=channel[c];
            seek.push_back(state.a);seek.push_back(state.b);
            for(int i=0;i<n;i+=14){
                i16 pcm[14]{};
                int length=min(n-i,14);
                for(int j=0;j<length;++j){
                    auto& f=mix[offset+i+j];
                    pcm[j]=i16(limit(int(round(c?f.b:f.a))));
                }
                auto packet=state.packet(pcm,length);
                if(!offset&&!i)state.co[16]=packet[0];
                data.insert(data.end(),packet.begin(),packet.begin()+1+(length+1)/2);
            }
            data.resize((data.size()+31)&~31);
        }
    }
    auto* f=fopen(target,"wb");
    if(!f)throw runtime_error("No output");
    for(auto& s:channel){
        fwrite(s.co,2,23,f);
        printf("Sound-to-error %.2f dB\n",10*log10(max(1.,s.signal)/max(1.,s.noise)));
    }
    fwrite(seek.data(),2,seek.size(),f);
    fwrite(data.data(),1,data.size(),f);
    if(fclose(f)!=0)throw runtime_error("Incomplete movie soundtrack");
}
void run(const char* name,const char* target,bool op){
    file=fopen(name,"rb");
    if(!file)throw runtime_error("No score");
    int n=take<int>(),ns=take<int>(),nn=take<int>(),music=take<int>();
    if(n<3200||n>rate*80||ns>512||nn>2048)throw runtime_error("Bad score header");
    vector<Frame> stems(n),mix(n);
    if(music)for(int ch=0;ch<2;++ch){
        Sample song;
        for(int i=0;i<min(song.n,n);++i)(ch?mix[i].b:mix[i].a)=song.data[i];
    }
    vector<Sample> sounds(ns);
    for(int i=0;i<nn;++i){
        Note note;
        render(note,sounds.at(note.id),stems);
    }
    if(fgetc(file)!=EOF)throw runtime_error("Unexpected score extension");
    fclose(file);
    float peak=0;
    double musicPower=0,fxPower=0;
    int clipped=0;
    for(int i=0;i<n;++i){
        for(int ch:{0,1}){
            float& x=ch?mix[i].b:mix[i].a;
            float y=ch?stems[i].b:stems[i].a;
            x*=op?.75f:.87f;
            musicPower+=double(x)*x;
            y*=op?.70f:music?.93f:.71f;
            fxPower+=double(y)*y;
            x+=y;
            peak=max(peak,abs(x));
            if(abs(x)>22000){++clipped;x=copysignf(22000+7900*tanhf((abs(x)-22000)/7900),x);}
            x*=clamp(float(n-i)/(rate*.18f),0.f,1.f);
        }
    }
    printf("Score RMS %.0f, voices and effects %.0f, max sum %.0f, limited %.3f%%\n",
        sqrt(musicPower/(2*n)),sqrt(fxPower/(2*n)),peak,100.*clipped/(2*n));
    write(mix,target);
}
}
int main(int argc,char** argv){
    if(argc!=4)return 1;
    score::run(argv[1],argv[2],string(argv[3])=="Opening");
}
