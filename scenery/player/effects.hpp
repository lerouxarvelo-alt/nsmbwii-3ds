#pragma once
// Tiny looping effects in the bottom row of each event sheet. The main engine
// can translate and stagger these with ordinary sprite blits and no shaders.
namespace atmosphere {

static float sq(float value) { return value*value; }
static float disk(float x, float y, float width, float height) {
    return sat(2.2f*(1.f-sq(x/width)-sq(y/height)));
}
static float sparkle(float x, float y, float k) {
    float core = sat(1.f - (fabs(x)+fabs(y))/k);
    float ray = sat(1.f - fabs(x*y)*2.8f/k) * sat(1.f - max(fabs(x),fabs(y))/(2.2f*k));
    return max(core, ray);
}
static void effect(int world, int frame) {
    int ix=(frame%4)*32, iy=96;
    float phase=frame*1.570796327f;
    float s=sinf(phase), c=cosf(phase);
    for(int j=aa; j<31*aa; ++j) for(int i=aa; i<31*aa; ++i){
        float x=(i+.5f)/aa-16, y=(j+.5f)/aa-16;
        float a=0;
        C tint=white;
        if(world==1 || world==6 || world==7) {
            // Wind through the exposed hills.
            y+=s*.7f;
            float cap=disk(x+2,y+1.4f,7+c*.65f,5.2f);
            float low=disk(x-1,y-2,13,4.f);
            float right=disk(x-6,y+.1f,5,4+s*.5f);
            float left=disk(x+9,y-1,4.5f,3.7f);
            a=.73f*max(max(cap,low),max(left,right));
            tint=mix(white,rgb(151,194,245),sat(.18f+.11f*y));
        } else if(world==2){
            // Short, fading sand trails.
            float q=y-.45f*sin(.4f*x+phase);
            a=.72f*max(disk(x+3.2f*c,q,9,.9f),disk(x-4*s,q-2.4f,5,.7f));
            a=max(a,.9f*disk(x-7*s,q+2,2,.78f));
            tint=rgb(255,247,189);
        } else if(world==3){
            for(int n=0;n<3;++n){
                float r=phase*.33333f+n*1.04719755f;
                float u=x*cosf(r)+y*sinf(r), v=-x*sinf(r)+y*cosf(r);
                a=max(a,disk(u,v,4.7f,.7f));
            }
            a=max(a,.16f*disk(x,y,6,6));
            tint=rgb(225,253,255);
        } else if(world==4){
            // White highlights on the sea surface.
            float q=y-.65f*sinf(.52f*x+phase);
            a=.86f*max(disk(x+2*s,q,10.5f,1.f),disk(x-3.5f*c,q+2.3f,5.8f,.7f));
            a=max(a,sparkle(x-3*c,y+1.7f,1.7f+.55f*s));
            tint=rgb(220,255,255);
        } else if(world==5){
            y-=s;
            a=.40f*disk(x,y,5+c,5+c);
            a=max(a,disk(x,y,1.3f+.3f*c,1.5f+.3f*c));
            tint=mix(rgb(255,251,112),rgb(255,255,249),disk(x,y,1.4f,1.4f));
        } else if(world==8){
            float q=x+.8f*sinf(phase+.5f*y);
            a=max(disk(q,y,1.4f,3+s),.2f*disk(q,y,4.f,6.f));
            a=max(a,.8f*disk(x-3.f,y+4+1.5f*c,.7f,1.2f));
            tint=mix(rgb(255,89,14),rgb(255,252,161),disk(q,y,1.1f,2.4f));
        } else if(world==9){
            a=sparkle(x,y,4+2.3f*s);
            a=max(a,.27f*disk(x,y,7+c,7+c));
            tint=mix(rgb(152,221,255),white,sat(a*1.6f));
        }
        tint.a=255;
        color[(j+iy*aa)*X+(i+ix*aa)]=tint*a;
    }
}
}
