// ETC1 uses two base colours per 4x4 region. Near-flat surfaces (notably
// the sky) benefit from the extra precision of the differential layout.
// Try both layouts per orientation. The in-game packet format is unchanged.
struct FilmBlocks{
    struct Stored {byte8 src[48],dst[8];uint16_t mask;bool valid;};
    static constexpr size_t capacity=32768;
    vector<Stored> cache=vector<Stored>(capacity);
    using Pixel=etc1::Pixel;
    struct Fit {
        int error=0x7fffffff;
        uint32_t select=0;
        int r=0,g=0,b=0,t=0;
    };
    struct Region {
        Pixel p[8];
        int index[8];
        int count=0,r=0,g=0,b=0;
        void add(Pixel q,int id){
            p[count]=q;index[count++]=id;
            r+=q.r;g+=q.g;b+=q.b;
        }
        Fit evaluate(int rr,int gg,int bb,bool flat)const{
            Fit f;
            int r=rr*8+rr/4,g=gg*8+gg/4,b=bb*8+bb/4;
            for(int t=0;t<(flat?4:8);++t){
                int err=0;
                uint32_t select=0;
                int red[4],green[4],blue[4];
                for(int i=0;i<4;++i){
                    int s=etc1::steps[t][i];
                    red[i]=etc1::bound(r+s,255);green[i]=etc1::bound(g+s,255);
                    blue[i]=etc1::bound(b+s,255);
                }
                for(int j=0;j<8;++j){
                    int best=0x7fffffff,code=0;
                    for(int i=0;i<4;++i){
                        int e=etc1::score(p[j],red[i],green[i],blue[i]);
                        if(e<best){best=e;code=i;}
                    }
                    err+=best;
                    if(err>=f.error)break;
                    select|=uint32_t((code&1)|((code>>1)<<16))<<index[j];
                }
                if(err<f.error)f={err,select,rr,gg,bb,t};
                if(!err)break;
            }
            return f;
        }
        int candidates(Fit* out,bool flat)const{
            int n=0;
            constexpr int offsets[]={0,-3,3,6,-6,12,-12,17,-17};
            for(int i=0;i<(flat?9:3);++i){
                auto level=[&](int sum){return etc1::bound(((sum+offsets[i]*8)*31+1020)/2040,31);};
                int rr=level(r),gg=level(g),bb=level(b);
                bool duplicate=false;
                for(int k=0;k<n;++k)
                    if(out[k].r==rr&&out[k].g==gg&&out[k].b==bb)duplicate=true;
                if(duplicate)continue;
                out[n++]=evaluate(rr,gg,bb,flat);
                if(!out[n-1].error)break;
            }
            return n;
        }
    };
    void block(byte8* dst,const byte8* tile,unsigned mask){
        byte8 src[48];
        for(int y=0;y<4;++y)memcpy(src+y*12,tile+y*24,12);
        uint32_t hash=2166136261u^mask;
        for(int i=0;i<48;i+=4){
            uint32_t v;memcpy(&v,src+i,4);hash=(hash^v)*16777619u;
        }
        auto& entry=cache[(hash^(hash>>16))&(capacity-1)];
        if(entry.valid&&entry.mask==mask&&!memcmp(src,entry.src,48)){memcpy(dst,entry.dst,8);return;}
        Pixel pix[16];
        int span=0;
        for(int x=0;x<4;++x)for(int y=0;y<4;++y){
            auto* p=src+3*(x+4*y);
            // At 400 x 240, a pupil can cover just two texels in a
            // skin-coloured block. Give those samples more weight when
            // fitting both orientations, only while the iris is visible.
            int index=x*4+y;
            bool ink=(mask&(1u<<index))&&p[0]<150&&p[2]>p[0]+27&&p[2]>p[1]+10;
            pix[index]={p[0],p[1],p[2],ink?3:1};
            for(int c=0;c<3;++c)span=max(span,abs(int(p[c])-src[c]));
        }
        uint32_t lo=0,hi=0;
        int best=0x7fffffff;
        for(int flip=0;flip<2&&best;++flip){
            auto a=etc1::fit(pix,flip,0),b=etc1::fit(pix,flip,1);
            if(a.error+b.error<best){
                best=a.error+b.error;lo=a.selector|b.selector;hi=a.base|b.base|flip;
            }
            if(!best)break;
            Region reg[2];
            for(int i=0;i<16;++i)reg[(i>>(flip?1:3))&1].add(pix[i],i);
            if(max({abs(reg[1].r-reg[0].r),abs(reg[1].g-reg[0].g),
                    abs(reg[1].b-reg[0].b)})>8*50)continue;
            Fit left[9],right[9];
            int l=reg[0].candidates(left,span<=12);
            int r=reg[1].candidates(right,span<=12);
            for(int i=0;i<l;++i)for(int j=0;j<r;++j){
                auto u=left[i],v=right[j];
                if(u.error+v.error>=best)continue;
                int dr=v.r-u.r,dg=v.g-u.g,db=v.b-u.b;
                if(min({dr,dg,db})< -4||max({dr,dg,db})>3)continue;
                best=u.error+v.error;
                lo=u.select|v.select;
                hi=(uint32_t(u.r*8+(dr&7))<<24)|(uint32_t(u.g*8+(dg&7))<<16)|
                   (uint32_t(u.b*8+(db&7))<<8)|(u.t<<5)|(v.t<<2)|2|flip;
            }
        }
        for(int i=0;i<4;++i){dst[i]=lo>>(8*i);dst[i+4]=hi>>(8*i);}
        memcpy(entry.src,src,48);memcpy(entry.dst,dst,8);entry.mask=mask;entry.valid=true;
    }
};
