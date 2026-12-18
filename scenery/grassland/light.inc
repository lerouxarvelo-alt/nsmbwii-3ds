// Handheld lighting for the World 1 diorama. Sample the actual UVs, including
// the texture orientation of each cap, ramp, bank and roof. The vertex tint
// keeps the density of the original hand-painted seams when reduced to ETC1.
namespace grassland {
inline float soft(float x){x=sat(x);return x*x*(3-2*x);}
inline C sky(float px,float py){
    float t=extra>=0?textures[extra].at(.5f,sat(py*2.1f/height+.015f),0,0).r/255.f:soft((py-15)/118);
    return mix(rgb(36,135,243),rgb(201,234,255),t);
}
inline C material(C t,float l){
    return rgb(t.r*l,t.g*l,t.b*l);
}
inline C finish(const Layer& l,C r,C t,C vertex,float s,float z,
                float h,float u,float v,float gloss,float rim,float sx,float sy,float& alpha){
    if(l.surface==Grass){
        // Source mip colours resolve into two broad mown bands. The raw
        // vertex ramp darkens only at the rolling lip and on vertical cuts.
        float shade=sat((vertex.g-75.f)/220.f);
        float green=soft((.66f*t.r+.34f*t.g-133.f)/75.f);
        C turf=mix(rgb(134,183,75),rgb(172,203,90),green);
        float speck=(t.g-201.f)*.0019f;
        return material(turf, (.62f+.41f*shade)*(1+speck));
    }
    if(l.surface==Cliff||l.surface==CutBank){
        C soil=material(t,.40f+.65f*sat(vertex.g/247.f));
        soil=rgb(soil.r*.88f,soil.g*.95f,soil.b*1.03f);
        if(l.surface==CutBank){
            float light=sat((h+105.f)/160.f);
            soil=material(soil,.57f+.46f*light);
        }
        return soil;
    }
    if(l.surface==Hill){
        float luma=sat((vertex.g-96.f)/213.f);
        float key= .79f+.225f*luma;
        C solid=material(t,key);
        // The cream sheen follows the rounded surface instead of stretching
        // the pattern over the top of the cylinder.
        return mix(solid,rgb(255,254,236),.072f+.19f*gloss+.10f*rim);
    }
    if(l.surface==Orchard){
        C live=material(t,.36f+.73f*sat(vertex.g/250.f));
        C edge=mix(rgb(93,213,47),rgb(160,254,91),sat(vertex.g/303.f));
        return mix(live,edge,.13f+.12f*gloss+.52f*rim);
    }
    if(l.surface==Fruit)return mix(r,rgb(255,189,95),.10f+.27f*gloss);
    if(l.surface==Hedge){
        C blade=material(t,.43f+.58f*sat(vertex.g/246.f));
        return mix(blade,rgb(221,249,117),.042f+.11f*rim);
    }
    if(l.surface==Rail){
        return mix(r,rgb(255,209,123),.32f);
    }
    if(l.surface==Enamel){
        C pipe=mix(r,t,.16f);
        return mix(pipe,rgb(255,255,202),.06f+.39f*gloss+.33f*rim);
    }
    if(l.surface==Bloom)return mix(t,r,.65f);
    if(l.surface==Mushroom){
        return mix(mix(r,t,.31f),rgb(255,242,199),.077f);
    }
    if(l.flags&4){
        // Two scales of the native caustic texture, with a soft shallow
        // reflection and gentle differences in the direction of the current.
        float value=t.r/255.f;
        float layer=textures[l.tx].at(u*1.69f+.16f,v*1.38f+.38f,1,1).r/255.f;
        float foam=textures[l.detail].at(u*.9f+.3f,v*1.4f+.36f,1,1).r/255.f;
        float f=.32f*value+.32f*layer+.36f*foam;
        C pool=mix(rgb(33,152,187),rgb(123,216,220),f);
        return mix(pool,rgb(203,239,241),soft((f-.76f)*4.f)*.28f);
    }
    if(l.flags&8){
        alpha=sat((1.f-v)*(.90f+.27f*t.r/255.f))*soft((1.f-v)*1.45f);
        return rgb(223,254,253);
    }
    if(l.surface==Unmarked || l.surface==Unlit){
        // Map CLR0 puts 100/255 on the waiting patrol. The ordinary mask
        // puts 69/255 on the first row. The bridges show the water or pit.
        return material(t,.87f);
    }
    if(l.surface==Paving)return material(t,.45f+.47f*sat(vertex.g/255.f));
    if(l.surface==Trail)return mix(r,rgb(181,130,67),.47f);
    if(l.flags&32){
        C stone=mix(r,t,.19f);
        if(s>860 && s<1060 && z<50 && h>96){
            if(r.r>r.g*1.29f && r.g<128 && h<165.f)
                return rgb(r.r*.84f+4.f,r.g*.95f+4.f,r.b*.54f+5.f);
            return mix(stone,rgb(stone.g*.92f,stone.g*.92f,stone.g*.87f+8.f),.42f);
        }
        return stone;
    }
    return r;
}
}
