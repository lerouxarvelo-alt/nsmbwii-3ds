#pragma once
#include "PatrolGoombaGame.hpp"
#include "PatrolGoombaData.hpp"

namespace patrol_goomba {

struct Instance {
    campaign_item::RigidModel model;
    unsigned clip,tick;

    void pose(const u8* data) {
        const auto& anim=motion[clip];
        const unsigned frame=tick%anim.frames;
        const unsigned eye=data[anim.eyes+frame];
        const auto* input=reinterpret_cast<const short*>(data+anim.matrix)+frame*72;
        const auto* point=reinterpret_cast<const short*>(data+rest);
        auto* out=reinterpret_cast<float*>(model.src+vertexStart);
        float palette[6][12];
        for(auto& joint:palette)
            for(int i=0;i<12;i++)
                joint[i]=*input++*((i&3)==3 ? 1.f/128 : 1.f/4096);
        for(unsigned i=0;i<vertexCount;i++,point+=9,out+=9){
            if(unsigned(point[6])>=6)continue;
            const auto* m=palette[point[6]];
            for(int j=0;j<3;j++,m+=4) {
                out[j]=(m[0]*point[0]+m[1]*point[1]+m[2]*point[2])*(1.f/128)+m[3];
                out[j+3]=(m[0]*point[3]+m[1]*point[4]+m[2]*point[5])*(1.f/16384);
            }
            if(i<eyeCount && eye<5) {
                out[6]=point[7]*(1.f/16384)+(eye%3)*.25f;
                out[7]=point[8]*(1.f/16384)+(eye/3)*.5f;
            }
        }
    }
};

static Instance actors[4];
static unsigned queued;
static void fetch(ResourceMgr* mgr) {
    if(!tier(campaign::levelKey(),0))return;
    for(const auto& item:models)
        campaign_item::RigidModel::load(mgr,item.key,item.path);
}
static void unload(ResourceMgr* mgr) {
    for(const auto& item:models)
        campaign_item::RigidModel::release(mgr,item.key);
}
static void dispose() {
    queued=0;
    for(auto& instance:actors)instance.model.clear();
    clear();
}
static bool valid(unsigned n) {
    const auto& m=actors[n].model;
    return m.object && m.valid(models[n].bytes,vertexCount) &&
           reinterpret_cast<const u32*>(m.src)[0x9e4/4]==vertexStart-0x9e4;
}
static void commit() {
    if(!queued)return;
    if(valid(0)) {
        dynamicgfx::finishDraws();
        for(unsigned i=0;i<queued;i++)
            if(valid(i))actors[i].pose(actors[0].model.src);
    }
    queued=0;
}

static bool present(ActorMultiState* a,Unit& unit) {
    if(unit.size<=1)return false;
    if(unit.phase==Finished)return true;
    if(queued>=4 || !Renderer::instance())return false;
    const auto& mesh=models[queued];
    auto& instance=actors[queued];
    if(!instance.model.prepare(mesh.key,mesh.bytes,vertexCount) || !valid(queued))
        return false;
    const bool pressing=unit.phase==Press;
    const bool splitting=unit.phase==Rise || unit.phase==Fall || unit.phase==Rebound;
    instance.clip=pressing ? 2 : splitting ? 3 : (unit.size==3 ? 0 : 1);
    instance.tick=pressing ? unit.age : unit.frame;

    const float scale=unit.size==3 ? 1.f : .666f;
    const float sy=sead::Mathf::sinIdx(a->rotation.y);
    const float cy=sead::Mathf::cosIdx(a->rotation.y);
    const auto roll=pressing ? 0 : a->rotation.x;
    const float sx=sead::Mathf::sinIdx(roll);
    const float cx=sead::Mathf::cosIdx(roll);
    Mtx34 m;
    m.rows[0][0]=cy; m.rows[0][1]=sy*sx; m.rows[0][2]=sy*cx;
    m.rows[1][0]=0;  m.rows[1][1]=cx;    m.rows[1][2]=-sx;
    m.rows[2][0]=-sy;m.rows[2][1]=cy*sx; m.rows[2][2]=cy*cx;
    m.rows[0][3]=a->position.x;
    m.rows[1][3]=a->position.y;
    m.rows[2][3]=a->position.z;
    instance.model.submit(m,scale);
    ++queued;
    return true;
}

// Stock E12FFF31 is BLX r1, forwarding the exact native draw overload.
mw_bl(0x001e5418)
void draw(ActorMultiState* a,void (*original)(ActorMultiState*)) {
    unsigned initial=roomTier(a);
    if(initial){
        auto* u=lookup(a,initial);
        if(u && present(a,*u))return;
    }
    original(a);
}
}
