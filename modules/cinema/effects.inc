// The camera track stores event positions in stage units. Particle motion
// is synthesized for the handheld rasterizer. Use the original smoke, ring,
// sparkle, star, petal, splash and highlight masks in the user's archive.
enum Mask { Smoke,Sphere,Star,Ring,Flash,Petal,Splash,Gold,Glow,Hit,Flare,
            Puff,Spark=Puff+9,Shine=Spark+10,MaskCount=Shine+10 };
static float random01(unsigned v) {
    v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;v^=v>>16;
    return (v&65535)/65535.f;
}
void billboard(Mask id,float x,float y,float depth,float radius,float tilt,C color,float opacity,
               float aspect=1,bool additive=false,int frame=0) {
    if(opacity<=0||radius<.35f||depth>=9400)return;
    float key=1.f/(9600.f-depth);
    float scale=h*.46875f*9600.f*key/cam.r;
    float cx=w*.5f+(x-cam.x)*scale,cy=h*.5f-(y-cam.y)*scale;
    float size=radius*scale,box=size*1.42f;
    int xmin=max(0,int(cx-box)),xmax=min(w-1,int(cx+box));
    int ymin=max(0,int(cy-box)),ymax=min(h-1,int(cy+box));
    if(xmin>xmax||ymin>ymax)return;
    float dx=cosf(tilt)*.5f/size,dy=sinf(tilt)*.5f/size;
    auto& mat=tex.at(tex.size()-MaskCount+id+frame);
    for(int j=ymin;j<=ymax;++j)for(int i=xmin;i<=xmax;++i){
        int dest=j*w+i;
        if(z[dest]>key)continue;
        float u=(i+.5f-cx)*dx-(j+.5f-cy)*dy,v=((j+.5f-cy)*dx+(i+.5f-cx)*dy)/aspect;
        if(fabsf(u)>.5f||fabsf(v)>.5f)continue;
        // Halo, ring and impact masks store a quadrant. Sampling them
        // as full images cuts the flash off at the emitter centre.
        bool quarter=id==Glow||id==Ring||id==Hit;
        C mask=quarter?mat.at(1.f-2.f*fabsf(u),1.f-2.f*fabsf(v),0,0):mat.at(.5f+u,.5f+v,0,0);
        float alpha=sat(mask.a/255.f*opacity);
        if(alpha<.004f)continue;
        C lit=color*((id==Glow?.79f:.48f)+(id==Glow?.21f:.52f)*(mask.r/255.f));
        px[dest]=additive?px[dest]+lit*alpha:mix(px[dest],lit,alpha);
    }
}
void shake(int t){
    for(auto& c:cues)if(c.type==6&&c.tick<=t){
        int age=t-c.tick;
        float amplitude=c.a>=10?4.f:c.a==3?1.2f:2.4f;
        if(age<20)cam.y+=amplitude*(1.f-age/20.f)*cosf(1.53f*age);
    }
}
// Each shell's colour, timing, position and trail lifespan come from the
// emitters. Integrate a small deterministic set of particles per shell.
void fireworks(const Cue& c,int age){
    const C tints[]={rgb(255,184,8),rgb(255,38,140),rgb(42,77,250),rgb(36,209,75)};
    int kind=c.a-100;
    if(kind<0||kind>=4||age>c.length||c.z<=0)return;
    float t=sat(float(age)/c.z);
    float x=c.b,y=c.c,depth=c.x;
    float size=c.y*.01f;
    C tint=tints[kind];
    float bright=sat(1.f-age/17.f);
    billboard(Glow,x,y,depth,size*(16+18*t),0,tint,bright*.56f);
    billboard(Hit,x,y,depth,size*(7+43*t),0,white,bright*.75f,1,true);
    for(int i=0;i<36;++i){
        unsigned seed=unsigned(c.tick*37+121*i);
        float variant=random01(seed);
        float angle=i*2.399963f+kind*.71f;
        float rate=(i%3?40.f:25.f)*(1.f+.3f*variant)*size;
        float f=sat(t*(1.f+.32f*random01(seed+12)));
        float opacity=sat((1-f)*2.3f);
        float vx=rate*cosf(angle),vy=rate*sinf(angle);
        float r=f*(2.f-f),sx=x+vx*r,sy=y+vy*r-f*f*18.f;
        for(int j=1;j<=3;++j){
            float p=f-.039f*j;
            if(p<=0)continue;
            float u=p*(2.f-p);
            billboard(Sphere,x+vx*u,y+vy*u-p*p*18.f,depth,size*1.7f,0,tint,opacity*(.76f-.17f*j));
        }
        billboard(Glow,sx,sy,depth,4.2f*size,angle,tint,opacity*.57f);
        billboard(Star,sx,sy,depth,3.8f*size,angle+f*2.7f,mix(tint,white,.53f),opacity);
        float g=(age-variant*21.f)/max(1,c.length-20);
        if(g<0||g>=1)continue;
        int frame=min(9,int(g*10.f));
        float rad=min(1.f,g*1.9f);
        float xx=x+vx*rad,yy=y+vy*rad-g*g*26.f;
        billboard(kind==2?Shine:Spark,xx,yy,depth,5.f*size,angle,white,
                  1.05f*(1-g*g),1,true,frame);
    }
}

void effects(int t){
    const C palette[]={rgb(255,84,54),rgb(255,216,44),rgb(38,180,255),rgb(95,230,81),rgb(255,97,184)};
    for(auto& c:cues)if(c.type==4&&c.tick<=t){
        int kind=c.a;
        int age=t-c.tick;
        if(age>220)continue;
        float x=c.b,y=c.c,depth=c.x,scale=c.y/100.f;
        if(kind>=100){fireworks(c,age);continue;}
        if(kind==5){
            for(int k=0;k<5;++k){
                float f=(age-k*34)/75.f;
                if(f<0||f>=1)continue;
                float bx=x-k*79,by=y+140+48*random01(k*81);
                auto color=palette[k];
                for(int i=0;i<24;++i){
                    float theta=6.2831853f*i/24;
                    float rad=(k%2?58:46)*f*(2.1f-f)*(.55f+random01(i+5*k)*.45f);
                    float sx=bx+cosf(theta)*rad,sy=by+sinf(theta)*rad-f*f*22;
                    billboard(Sphere,sx,sy,depth,4.5f*(1.12f-f),theta,color,1-f,1,true);
                }
            }
            continue;
        }
        const bool blast=kind==8,burst=kind==9,cream=kind==1||kind==2;
        const bool collapse=kind==18||kind==19;
        const bool heavy=kind==0||kind==3||kind==11||kind==12||kind==13||collapse;
        int n=blast?23:burst?75:cream?22:collapse?48:heavy?21:10;
        if(burst||blast){
            float f=age/25.f;
            if(f<1){
                float size=scale*f*(2-f);
                billboard(Ring,x,y,depth,6+105*size,0,rgb(255,244,188),.91f*(1-f),1,true);
                billboard(Hit,x,y,depth,64*(1-f),0,white,1-f,1,true);
                billboard(Flare,x,y,depth,108*(1-f),0,rgb(255,216,133),1-f,1,true);
            }
            for(int i=0;i<25;++i){
                float a=6.2831853f*i/25;
                float k=age/(i%3?20.f:30.f);
                if(k>=1)continue;
                float dist=(34+65*random01(i*73))*scale*k*(2-k);
                float xx=x+cosf(a)*dist,yy=y+sinf(a)*dist-35*k*k;
                billboard(i%3?Petal:Gold,xx,yy,depth-4,scale*(i%3?4:10)*(1-k*k),
                          a+3*k,rgb(255,217,61),1-k*k,.85f);
            }
        }
        for(int i=0;i<n;++i) {
            unsigned seed=unsigned(c.tick*67+161*i);
            float r=random01(seed),s=random01(seed+4),a=random01(seed+7);
            float life=c.z>0?c.z:(burst?85.f:collapse?70.f:30.f);
            float delay=c.length>1?s*c.length:i%4;
            float f=(age-delay)/(life*(.78f+.22f*r));
            if(f<0||f>=1)continue;
            float side=i%2==0?1.f:-1.f;
            float spin=f*3.5f*side;
            int puff=min(8,int(f*9));
            if(burst){
                float theta=6.2831853f*s;
                float dist=scale*(44+156*a)*f*(2-f);
                float bx=x+cosf(theta)*dist,by=y+sinf(theta)*dist-136*f*f;
                bool glint=i%4==1;
                C tint=glint?rgb(254,234,176):palette[i%5];
                billboard(glint?Spark:i%3==0?Gold:Petal,bx,by,depth-i,scale*(glint?15:7)*(1-.55f*f),
                          spin*1.4f,tint,1-f*f,.75f,glint,glint?min(9,int(10*f)):0);
            }else if(cream){
                float bx=x+side*(11+34*a)*f,by=y+f*(117*(.6f+.5f*s)-113*f);
                billboard(i%3?Sphere:Puff,bx,by,depth+18,scale*(i%3?1.7f+3.9f*r:10),spin,
                          rgb(255,244,218),1-f*f,1,false,i%3?0:puff);
            }else if(kind==19){
                float xx=x+side*(7+88*s)*f,yy=y+f*(52*a-272*f);
                billboard(Splash,xx,yy,depth+i,scale*(2+7*r),spin,rgb(136,116,97),1-f*f);
            }else{
                float dist=scale*(3+(heavy?46:24)*f*(.4f+1.1f*s));
                if(blast)dist*=3;
                float bx=x+side*dist;
                float by=y+(blast?53:collapse?70:13)*f*a;
                if(kind==11){bx=x+side*dist*1.3f;by=y+f*f*24;}
                if(kind==18){bx=x-374*s+35*f;by=y+f*(21+139*a);}
                C tint=collapse?rgb(239,215,199):rgb(255,253,247);
                float size=scale*(.35f+.65f*r)*(blast||collapse?46:heavy?20:10)*(.56f+1.23f*f);
                billboard(Puff,bx,by+size*.41f,depth+6,size,spin*.49f,tint,
                        (collapse?.74f:1.f)*(1-f*f),.82f,false,puff);
            }
        }
    }
}
