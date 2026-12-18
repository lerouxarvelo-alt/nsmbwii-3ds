#pragma once
static void drawUnlock(Panes& p) {
    int count=0;
    auto glow=[&](int x,int y,int size,bool star){
        x-=viewX;y-=viewY;
        if(count>=16||size<=0||x<-10||x>410||y<-12||y>252)return;
        p.blit(p.numbered("WiyGlow",count++),x-size/2,y-size/2,star?208:232,144,18,18,size,size);
    };
    if(reveal.visible()){
        using R=opening::Reveal;
        int t=reveal.tick;
        if(reveal.style==R::Route){
            for(int j=0;j<reveal.count;++j){
                for(int k=0;k<(reveal.count==1?10:reveal.count==2?6:4);++k) {
                    int frame=t-14-k*2;
                    if(frame<0||frame>54)continue;
                    auto a=reveal.path[j].at(frame);
                    glow(a.x,a.y,k==0?19:11-k,(k&1)==0);
                }
            }
        }else if(reveal.launch()){
            for(int k=0;k<14;++k){
                int n=t-28-k;
                if(n>=0)glow(trip.x+3*n,trip.y-15-6*n,20-k,k%3==0);
            }
        }
        int n=t-(reveal.style==R::Route?68:14);
        if(n>=0&&n<30){
            for(int j=0;j<(reveal.count?reveal.count:1);++j){
                opening::Frame a=reveal.count?reveal.path[j].at(54):opening::Frame{trip.x,trip.y};
                for(int k=0;k<8;++k){
                    const int vx[]={3,2,0,-2,-3,-2,0,2};
                    const int vy[]={0,-2,-3,-2,0,2,3,2};
                    glow(a.x+vx[k]*n/2,a.y+vy[k]*n/2-n/3,17-n/2,true);
                }
            }
        }
    }
    while(count<16)p.show(p.numbered("WiyGlow",count++),false);
}
