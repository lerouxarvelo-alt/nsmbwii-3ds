#pragma once
#include "WiiItem.hpp"

namespace campaign_prop {
struct Mesh {
    const char* key;
    const char* path;
    unsigned bytes;
    unsigned count;
    void load(ResourceMgr* mgr)const {campaign_item::ItemModel::load(mgr,key,path);}
    void unload(ResourceMgr* mgr)const {campaign_item::ItemModel::release(mgr,key);}
};

// No slot can be re-bound while a model is in the GPU queue. Assign
// separate, bounded instances per mesh and release after the room fence.
struct Instance {
    campaign_item::ItemModel object;
    bool put(const Mesh& mesh,float x,float y,float z,float sx=1,float sy=1,float sz=1) {
        if(!Renderer::instance() || !object.prepare(mesh.key,mesh.bytes,mesh.count))return false;
        Mtx34 m;
        for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)m.rows[i][j]=0;
        m.rows[0][0]=sx;m.rows[1][1]=sy;m.rows[2][2]=sz;
        m.rows[0][3]=x;m.rows[1][3]=y;m.rows[2][3]=z;
        object.submit(m);
        return true;
    }
    // Gold's item render pass enlarges the mesh around its local origin.
    // World-sized props must retain the pixel spacing of their path nodes.
    bool atPixels(const Mesh& mesh,float x,float y,float z,float sx=1,float sy=1,float sz=1) {
        constexpr float native=1.f/1.2f;
        return put(mesh,x,y,z,sx*native,sy*native,sz*native);
    }
    void clear(){object.clear();}
};
}
