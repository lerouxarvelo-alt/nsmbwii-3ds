// Temporary stage data is generated from the user's message bank and font.
// Blend once in the oversampled renderer. The handheld decodes ordinary ETC1.
struct Caption {
    int width=0,height=0;
    vector<byte8> source;
    void load(){
        width=get<int>();height=get<int>();
        if(width<0||width>4096||height<0||height>96||(!width)!=(!height))
            throw runtime_error("Invalid prepared caption");
        source=many<byte8>(width*height);
    }
    void draw(vector<C>& target,int w,int h,int tick) const{
        if(source.empty()||tick<=60||tick>=525)return;
        // The window animation lasts 30 Wii ticks in each direction.
        float lab=sat(min(tick-60,525-tick)/30.f);
        float k=lab*lab*(3.f-2.f*lab);
        const float cx=w*.5f,cy=h*.3125f;
        const float sx=.625f*w/float(width),sy=.063f*h/float(height);
        for(int y=int(cy-h*.125f);y<cy+h*.125f;++y)for(int x=w/7;x<6*w/7;++x){
            auto& c=target[y*w+x];
            float rx=sat((w*.355f-abs(x+.5f-cx))/(w*.07f));
            float ry=sat((h*.118f-abs(y+.5f-cy))/(h*.094f));
            c=mix(c,white,k*.93f*rx*ry*ry*(3.f-2.f*ry));
        }
        for(int i=0;i<2;++i){
            const float dx=i?0.f:w*.004f, dy=i?0.f:h*.006f;
            for(int y=int(cy-h*.05f);y<cy+h*.05f;++y){
                int j=int(floor((y+.5f-cy-dy)/sy+height*.5f));
                if(j<0||j>=height)continue;
                for(int x=w/6;x<5*w/6;++x){
                    int a=int(floor((x+.5f-cx-dx)/sx+width*.5f));
                    if(a<0||a>=width)continue;
                    const auto raw=source[j*width+a];
                    if(!raw)continue;
                    float alpha=(raw>>4)*(1.f/15);
                    float coverage=(raw&15)*(1.f/15);
                    C ink=i?mix(white,rgb(231,41,64),coverage):rgb(210,130,132);
                    C& c=target[y*w+x];
                    c=mix(c,ink,k*alpha*(i?1.f:.50f));
                }
            }
        }
    }
};
