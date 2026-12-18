#pragma once
// Wii OBJ_LARRY. The controller supplies world coordinates, the CHR and
// SRT clocks and the transformation weight. Collision stays with the arena.
#ifndef LARRY_BLOCKS_HOST_TEST
#include "WiiItem.hpp"
#endif

namespace larry_blocks {
struct Mesh {
    const char* key;
    const char* path;
    unsigned bytes,vertex,points,split,rest,effect;
    constexpr bool valid() const {
        return points && points<4096 && vertex>=0x4b80 && split<points &&
               vertex+36*points<=rest && rest+16*points==effect &&
               effect+64*64*3+32*32<=bytes;
    }
};
}
#include "WiiLarryBlocksData.hpp"

namespace larry_blocks {
static_assert(meshes[0].valid() && meshes[1].valid(),"Invalid Wii Larry geometry");

struct Pose {
    float top;
    unsigned magic;
    float frame,glow;
};

static float clamp(float v,float end) { return v<=0.f?0.f:v>=end?end:v; }
static unsigned char channel(float v) { return static_cast<unsigned char>(clamp(v+.5f,255.f)); }

static float yaw(float time) {
    // Decode the original pair of 92/256-degree tangents as a Hermite
    // curve. The second joint turns once over the looping 999-frame clip.
    if(!(time>=0.f && time<16777216.f))return 0.f;
    const float t=(time-unsigned(time/turn)*turn)/turn;
    return t + (360.f-turn*(92.f/256.f))/360.f*t*(1.f-t)*(2.f*t-1.f);
}

static void light(unsigned char* out,float side,float ny) {
    // Horizontal samples of the material's blue and magenta highlights.
    // Alpha drives the base texture multiplier, leaving RGB for the glow.
    static constexpr unsigned char curve[11][4]={
        {31,31,34,180},{36,38,40,213},{38,41,42,230},{47,42,48,227},
        {59,40,55,222},{74,37,67,210},{85,34,75,197},{91,31,79,182},
        {85,26,71,166},{71,20,62,137},{50,15,44,110}
    };
    const float f=clamp((side+1.f)*5.f,10.f);
    const unsigned k=f>=10.f?9:unsigned(f);
    const float t=f-k;
    for(unsigned i=0;i<4;++i) {
        const float a=curve[k][i],b=curve[k+1][i];
        out[i]=channel(a+(b-a)*t+ny*(i==3?24.f:30.f));
    }
}

static void magic(unsigned char* tint,const unsigned char* palette,const Pose& pose,
                  float x,float y) {
    // Material slot 3 is projected five times by camera 1. Slot 4 gives
    // the mirror-wrapped indirect texture. Keep the star pattern fixed.
    const float u=repeats*(.5f+x/412.8f);
    const float v=repeats*((-320.f-y)/224.f);
    int a=int((8.f+u)*32.f)&63;
    int b=int((8.f+v)*32.f)&63;
    const auto* indirect=palette+64*64*3;
    const int shift=indirect[(b>=32?63-b:b)*32+(a>=32?63-a:a)]-128;
    const float move=repeats*(float(pose.magic%period)/period);
    const int row=int((8.f+v-move)*64.f+shift*.046875f)&63;
    const int col=int((8.f+u)*64.f)&63;
    const auto* scan=palette+3*(row*64+col);
    const float weight=clamp(pose.glow,1.f)*(128.f/255.f);
    for(unsigned i=0;i<3;++i)tint[i]=channel(tint[i]+weight*(scan[i]-tint[i]));
    tint[3]=channel(tint[3]*(1.f-weight));
}

static void preparePose(unsigned char* data,const Mesh& mesh,unsigned size,const Pose& pose,
                        float sine,float cosine) {
    const auto* neutral=reinterpret_cast<const float*>(data+mesh.rest);
    auto* point=reinterpret_cast<float*>(data+mesh.vertex);
    const float radius=size?40.f:32.f;
    for(unsigned i=0;i<mesh.points;++i,point+=9,neutral+=4) {
        if(i>=mesh.split) {
            // Rotate the lower joint from its bind position every frame.
            // The cap, normals along Y, texture seam and face order stay put.
            point[0]=neutral[0]*cosine+neutral[1]*sine;
            point[2]=neutral[1]*cosine-neutral[0]*sine;
            point[3]=neutral[2]*cosine+neutral[3]*sine;
            point[5]=neutral[3]*cosine-neutral[2]*sine;
        }
        auto* color=reinterpret_cast<unsigned char*>(point+8);
        light(color,point[0]/radius,point[4]);
        if(pose.glow>0.f)magic(color,data+mesh.effect,pose,point[0],pose.top+point[1]-56.f);
    }
}

#ifndef LARRY_BLOCKS_HOST_TEST
using campaign_item::RigidModel;
static RigidModel models[5];
static Pose queued[2];
static unsigned pending;
static bool loaded;

static void fetch(ResourceMgr* mgr) {
    if(!mgr || loaded || campaign::levelKey()!=0x0118)return;
    for(const auto& mesh:meshes)RigidModel::load(mgr,mesh.key,mesh.path);
    loaded=true;
}

static void clear() {
    pending=0;
    for(auto& item:models)item.clear();
}

static void unload(ResourceMgr* mgr) {
    pending=0;
    if(loaded)for(const auto& mesh:meshes)RigidModel::release(mgr,mesh.key);
    loaded=false;
}

static bool draw(unsigned index,float centerX,float topY,float centerZ,
                 unsigned magicFrame=0,float spinFrame=0.f,float glow=0.f) {
    if(!loaded || index>=5 || !Renderer::instance() || campaign::levelKey()!=0x0118)return false;
    const auto* stage=StageInfo::instance();
    if(!stage || stage->area!=1)return false;
    const unsigned size=index&1;
    const auto& mesh=meshes[size];
    auto& item=models[index];
    if(!item.prepare(mesh.key,mesh.bytes,mesh.points))return false;
    // Each size has one shared vertex buffer and one source clock.
    queued[size]={topY,magicFrame,spinFrame,glow};
    pending|=1u<<index;
    Mtx34 m;
    m.rows[0][0]=1;m.rows[0][1]=0;m.rows[0][2]=0;m.rows[0][3]=centerX;
    m.rows[1][0]=0;m.rows[1][1]=1;m.rows[1][2]=0;m.rows[1][3]=topY-56.f;
    m.rows[2][0]=0;m.rows[2][1]=0;m.rows[2][2]=1;m.rows[2][3]=centerZ;
    item.submit(m);
    return true;
}

// Call once after dynamicgfx::finishDraws(), before the new GPU list.
static void commit() {
    unsigned sizes=0;
    for(unsigned i=0;i<5 && pending;++i) {
        const unsigned size=i&1;
        if(!(pending&(1u<<i)) || (sizes&(1u<<size)))continue;
        const auto& item=models[i];
        const auto& mesh=meshes[size];
        if(!item.object || !item.valid(mesh.bytes,mesh.points) ||
           reinterpret_cast<const unsigned*>(item.src)[0x9e4/4]!=mesh.vertex-0x9e4)continue;
        const auto& pose=queued[size];
        const unsigned phase=unsigned(yaw(pose.frame)*65536.f)<<16;
        preparePose(item.src,mesh,size,pose,sead::Mathf::sinIdx(phase),sead::Mathf::cosIdx(phase));
        sizes|=1u<<size;
    }
    pending=0;
}
#endif
} // namespace larry_blocks
