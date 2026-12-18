#pragma once
#include "WiiItem.hpp"
namespace riding {
using campaign_item::ItemModel;

struct Model:ItemModel {
    bool pending,vertical;
    Animation displayed;
    static void fetch(ResourceMgr* mgr) {
        if(eligible(campaign::levelKey()))load(mgr,"WiiYoshi","Item/WiiYoshi");
    }
    static void unload(ResourceMgr* mgr) {
        release(mgr,"WiiYoshi");
    }
    bool make() {
        return prepare("WiiYoshi",assetSize,sizeof(rest)/sizeof(rest[0]));
    }
    void draw(const Rider& r,float z,const Goal& goal,const MarioModel* rig) {
        if(!object || !r.active())return;
        displayed=r.pose;
        // A full side profile extends beyond the pipe body. Follow
        // the player's turn towards the camera in vertical pipes.
        const float sn=vertical?0.f:r.dir*.9396926f;
        const float cs=vertical?1.f:.3420201f;
        Mtx34 m;
        m.rows[0][0]=cs;m.rows[0][1]=0;m.rows[0][2]=sn;m.rows[0][3]=r.x;
        m.rows[1][0]=0;m.rows[1][1]=1;m.rows[1][2]=0;m.rows[1][3]=r.y;
        m.rows[2][0]=-sn;m.rows[2][1]=0;m.rows[2][2]=cs;m.rows[2][3]=z;
        if(rig && r.mounted())goal.anchor(rig->baseMtxSRT,m);
        submit(m);
        pending=true;
    }
    void commit() {
        if(!pending)return;
        pending=false;
        if(object && valid(assetSize,sizeof(rest)/sizeof(rest[0])) &&
           reinterpret_cast<const u32*>(src)[0x9e4/4]==vertexStart-0x9e4)
            displayed.skin(reinterpret_cast<float*>(src+vertexStart));
    }
    void clear() {
        pending=vertical=false;
        ItemModel::clear();
    }
};
} // namespace riding
