// Orthographic light map built from the same skinned mesh as the final
// pass. The centre is snapped to whole light texels to avoid shimmer
// during slow camera travel. The sky and transparent sprites never cast.
struct Sunshine {
    static constexpr int width=768;
    vector<float> depth=vector<float>(width*width);
    vector<V> corners;
    float sx=0,sy=0,pitch=0;
    bool enabled=false;
    static bool lit(int flags){
        return (flags&(Person|Vehicle|Varnish|Cake|Bunting|Floor)) && !(flags&(Back|Sky|Shadow|Transparent|Cloth));
    }
    V coord(V p)const{
        return {(.797f*p.x+.603f*p.z)*pitch+sx,
                (.411f*p.x+.729f*p.y-.543f*p.z)*pitch+sy,
                (-.44f*p.x+.68f*p.y+.582f*p.z)*pitch};
    }
    void cast(V a,V b,V c){
        int x0=max(0,int(ceilf(min({a.x,b.x,c.x})))),x1=min(width-1,int(max({a.x,b.x,c.x})));
        int y0=max(0,int(ceilf(min({a.y,b.y,c.y})))),y1=min(width-1,int(max({a.y,b.y,c.y})));
        if(x0>x1||y0>y1)return;
        float dx=b.x-a.x,dy=b.y-a.y,ex=c.x-a.x,ey=c.y-a.y;
        float area=dx*ey-dy*ex;
        if(fabsf(area)<.001f)return;
        float q=1.f/area;
        dx*=q;dy*=q;ex*=q;ey*=q;
        for(int y=y0;y<=y1;++y){
            float h=y-a.y;
            for(int x=x0;x<=x1;++x){
                float w=x-a.x;
                float u=w*ey-h*ex,v=h*dx-w*dy;
                if(min(u,v)<0||u+v>1)continue;
                auto& t=depth[y*width+x];
                t=max(t,a.z+(b.z-a.z)*u+(c.z-a.z)*v);
            }
        }
    }
    void begin(const vector<Actor>& actors,const Camera& cam,int t){
        enabled=cam.r<245.f&&fabsf(cam.x)<1200;
        if(!enabled)return;
        pitch=width/(4.5f*cam.r);
        sx=width*.5f-roundf(.797f*cam.x*pitch);
        sy=width*.5f-roundf((.411f*cam.x+.729f*cam.y)*pitch);
        fill(depth.begin(),depth.end(),-1e10f);
        for(auto& a:actors)if(a.visible(t)){
            for(auto& mat:a.layers){
                if(!lit(mat.flags)||(mat.flags&Floor))continue;
                corners.resize(mat.nv);
                for(int i=0;i<mat.nv;++i){
                    auto& p=mat.vertices[i];
                    corners[i]=coord(a.placed[p.bone].apply(p.pos));
                }
                for(auto& tri:mat.tris)cast(corners[tri.a],corners[tri.b],corners[tri.c]);
            }
        }
    }
    float sample(V p)const{
        int x=int(p.x),y=int(p.y);
        if(x<1||y<1||x>=width-2||y>=width-2)return 0.f;
        float u=p.x-x,v=p.y-y;
        auto* tex=&depth[y*width+x];
        auto shadow=[&](int i){return sat((tex[i]-p.z)*.52f);};
        return (shadow(0)*(1-u)+shadow(1)*u)*(1-v)+(shadow(width)*(1-u)+shadow(width+1)*u)*v;
    }
} sun;

// The CPU lighting pass is evaluated on the skinned mesh before projection.
// Fragment decals retain their own authored coordinates and wrap modes.
FramePoint project(const Raw& a,const M& m,const Batch& b,int index)const{
    V q=m.apply(a.pos),n=m.apply(a.normal,false);
    int flags=b.flags;
    // The low edge of the distant ridge sits behind the walkable floor.
    // Continue it below the horizon in the handheld's taller frame.
    if((flags&Back) && (flags&Landscape) && q.z< -1800.f)
        q.y-=max(0.f,16.f-q.y)*.75f+cam.y*.164f;
    float along=9600.f-q.z;
    float inv=1.f/max(along,1.f),f=h*.46875f*9600.f/cam.r*inv;
    float normal=1.f/sqrtf(max(n.x*n.x+n.y*n.y+n.z*n.z,.000001f));
    float nx=n.x*normal,ny=n.y*normal,nz=n.z*normal;
    float key=sat(-.44f*nx+.68f*ny+.582f*nz);
    float sky=sat(.5f+.5f*ny);
    float rim=1.f-sat(nz);
    float bounce=sat(.79f*nx-.18f*ny+.46f*nz);
    float hot=sat(-.245f*nx+.385f*ny+.890f*nz);
    hot*=hot; hot*=hot; hot*=hot; hot*=hot;
    C tint;
    if(flags&Back){
        tint=rgb(a.col[0],a.col[1],a.col[2]);
    }else{
        // Sunlight from the upper left, soft blue ambient and a warm bounce.
        C factor=rgb(.448f+.167f*sky+.72f*key+.093f*bounce,
                     .429f+.202f*sky+.669f*key+.137f*bounce,
                     .522f+.257f*sky+.512f*key+.164f*bounce,1.f);
        if(flags&Person){
            factor.r+=.105f;factor.g+=.100f;factor.b+=.098f;
        }
        if(flags&Wall){
            factor.r*=.911f;factor.g*=.918f;factor.b*=.933f;
        }
        if(flags&Floor){
            factor=rgb(1.01f,.99f,.99f);
        }
        tint=rgb(a.col[0]*factor.r,a.col[1]*factor.g,a.col[2]*factor.b);
    }
    tint.a=a.col[3];
    float gloss=0;
    rim=rim*rim*sat(.64f*sky+.36f*key);
    if(flags&Person)gloss=.075f*hot+.115f*rim;
    if(flags&Varnish)gloss=.18f*hot+.145f*rim;
    if(flags&Metal)gloss=.43f*hot+.26f*rim;
    if(flags&Cloth)gloss=.10f*hot+.18f*rim;
    if(flags&Cake)gloss=.14f*hot+.075f*rim;
    // Read the light maps and reflective captures in view-normal space.
    // Their intensity is stored separately from the base colour and alpha.
    float nu=.5f-.49f*nx,nv=.5f-.49f*ny;
    if(b.diffuse>=0 && !(flags&(Back|Floor))){
        float light=tex[b.diffuse].at(nu,nv,0,0).r;
        float lift=.84f+light*.00146f;
        tint.r*=lift;tint.g*=lift;tint.b*=.25f+.75f*lift;
    }
    if(b.specular>=0&&!(flags&Back)){
        float light=tex[b.specular].at(nu,nv,0,0).r;
        gloss+=sat((light-54.f)/201.f)*(flags&Person?.105f:.071f);
    }
    if(b.reflection>=0){
        C q=tex[b.reflection].at(nu,nv,0,0);
        float strength=flags&Metal?.30f:flags&Varnish?.18f:.105f;
        gloss+=strength*sat((q.r+q.g+q.b)/765.f);
    }
    if(flags&Opening){
        // Cast materials use texture and light maps. The authored grayscale
        // vertex colors are not an additional source of ambient occlusion.
        // Reserve light on the eye patterns so blinks survive quantization.
        if(flags&Textured){
            float light=b.diffuse>=0?tex[b.diffuse].at(nu,nv,0,0).r/255.f:key;
            float diffuse=.405f+.285f*sky+.26f*key+.39f*light+.092f*bounce;
            if(flags&Face)diffuse=.145f+.91f*diffuse;
            if(flags&Eye)diffuse=.48f+.55f*diffuse;
            tint=rgb(b.color0.x*diffuse,b.color0.y*diffuse,b.color0.z*diffuse,a.col[3]);
            gloss*=flags&Eye?.065f:flags&Face?.44f:.93f;
        }else if(flags&(Cream|Icing)){
            float diffuse=.684f+.195f*sky+.292f*key+.075f*bounce;
            tint=rgb(255*diffuse,253*diffuse,242*diffuse,a.col[3]);
            gloss*=.45f;
        }else if(flags&Wall){
            float diffuse=.752f+.138f*sky+.092f*key+.04f*bounce;
            float lift=.115f;
            tint=rgb((a.col[0]*(1-lift)+255*lift)*diffuse,
                     (a.col[1]*(1-lift)+255*lift)*diffuse*1.018f,
                     (a.col[2]*(1-lift)+255*lift)*diffuse*1.027f,a.col[3]);
            gloss*=.36f;
        }else if((flags&(Varnish|Cake|Vehicle))&&!(flags&Cloth)){
            float diffuse=.647f+.22f*sky+.287f*key+.08f*bounce;
            float c=flags&Cake?.62f:.84f;
            tint=rgb((a.col[0]*c+255*(1-c))*diffuse,
                     (a.col[1]*c+255*(1-c))*diffuse,
                     (a.col[2]*c+255*(1-c))*diffuse*.975f,a.col[3]);
            gloss*=.66f;
        }
    }
    float u=a.u,v=a.v;
    UV detail=b.extra>=0?b.uv[index]:UV{};
    if(!b.waves.empty()){
        if(b.extra>=0)detail.u+=b.phase;
        else if(b.angle!=0){
            float x=u-.5f,y=v-.5f;
            u=.5f+x*b.cosine-y*b.sine-b.phase;
            v=.5f+y*b.cosine+x*b.sine;
        }else u-=b.phase;
    }
    V shadow=sun.coord(q);
    shadow.z+=1.03f+2.4f*(1-key);
    return {w*.5f+(q.x-cam.x)*f,h*.5f-(q.y-cam.y)*f,along>0?inv:-1.f,
            u*inv,v*inv,detail.u*inv,detail.v*inv,gloss,key,tint,shadow,a.col[0]/255.f};
}

C sample(const Batch& layer,const Texture* tex0,float u,float v,float du,float dv)const{
    int flags=layer.flags;
    if(flags&Black)return rgb(0,0,0);
    if(!tex0)return white;
    if((flags&(Cloud|Pennant)) && layer.extra>=0){
        // The second UV set drives the normal displacement texture.
        float wave=tex[layer.extra].at(du,dv,1,1).r/255.f-.5f;
        v+=wave*(flags&Pennant?.115f:.055f);
        if(flags&Cloud)u+=wave*.022f;
    }
    C base=tex0->at(u,v,layer.ws,layer.wt);
    if(flags&(Cream|Icing)){
        base.r=min(255.f,base.r*layer.color0.x/255.f+layer.k0.x);
        base.g=min(255.f,base.g*layer.color0.y/255.f+layer.k0.y);
        base.b=min(255.f,base.b*layer.color0.z/255.f+layer.k0.z);
    }
    if(flags&Gradient){
        auto hi=layer.color0,lo=layer.color1;
        base=mix(rgb(lo.x,lo.y,lo.z),rgb(hi.x,hi.y,hi.z),base.r/255.f);
    }
    if(flags&Cloth){
        // The Bowser crest is a transparent decal over an opaque envelope.
        float cloth=tex[layer.extra].at(du,dv,2,2).r;
        C fabric=rgb(51+1.08f*cloth,55+1.12f*cloth,51+1.04f*cloth);
        C crest=rgb(base.r*1.025f+23,base.g+14,base.b+31);
        return mix(fabric,crest,base.a/255.f);
    }
    if(flags&Bunting){
        float stripe=(floorf(u)+.5f)*.125f;
        C band=tex[layer.extra].at(stripe,.5f,1,0);
        base=rgb(band.r*base.r/239.f,band.g*base.g/239.f,band.b*base.b/239.f,base.a);
    }
    if(flags&Gift){
        C sticker=tex[layer.extra].at(du,dv,flags&MirrorS?2:0,flags&MirrorT?2:0);
        C wrap=flags&Gradient?base:rgb(148+base.r*.42f,102+base.r*.56f,96+base.r*.52f);
        base=mix(wrap,sticker,sticker.a/255.f);
        base.a=255;
    }
    // RGB5A3 body textures use alpha to control the light map. Rendering
    // that channel as a cutout removes the eyes and exposes back faces.
    if((flags&Person) || ((flags&Varnish) && !(flags&Transparent)))base.a=255;
    return base;
}

// Cast a soft contact footprint on the part of the stage visible beneath
// each grounded actor. Follow the bottom of the animated mesh rather than
// the root bone so jumps, the travelling cake and lifted baskets all work.
void shadows(int tick){
    if(cam.r>245)return;
    for(auto& actor:actors){
        if(!actor.visible(tick)||actor.layers.empty())continue;
        int mask=actor.layers[0].flags;
        if(!(mask&(Person|Vehicle|Cake)))continue;
        float left=1e6f,right=-1e6f,low=1e6f,deep=1e6f,front=-1e6f,high=-1e6f;
        for(auto &layer:actor.layers){
            if(layer.flags&(Transparent|Cloth))continue;
            for(auto& v:layer.vertices){
                V q=actor.placed[v.bone].apply(v.pos);
                left=min(left,q.x);right=max(right,q.x);
                low=min(low,q.y);high=max(high,q.y);
                front=max(front,q.z);deep=min(deep,q.z);
            }
        }
        float span=right-left,tall=high-low;
        if(span<1.f||span>180.f||tall<1.f||low>57.f||low< -36.f)continue;
        float altitude=sat(low/58.f);
        float scale=h*.46875f*9600.f/((9600.f-(front+deep)*.5f)*cam.r);
        float cx=w*.5f+(.5f*(left+right)+.06f*tall-cam.x)*scale;
        float cy=h*.5f+(cam.y-.12f)*scale;
        float rx=scale*(.61f*span+.09f*min(tall,45.f)+3.f*altitude);
        float ry=min(rx*.23f,5.f*aa);
        if(rx<=.2f||ry<=.2f)continue;
        int x0=max(0,int(cx-rx)),x1=min(w-1,int(cx+rx));
        int y0=max(0,int(cy-ry)),y1=min(h-1,int(cy+ry));
        for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){
            float u=(x+.5f-cx)/rx,v=(y+.5f-cy)/ry;
            float opacity=sat((1-u*u-v*v)*1.17f);
            opacity*=opacity*.48f*(1-altitude);
            auto& target=px[y*w+x];
            target=mix(target,rgb(30,17,51),opacity);
        }
    }
}
