#pragma once
#include "Copy.hpp"
#include "WiiMeshes.hpp"
#include "SuitCore.hpp"
#include "DynamicGfx.hpp"
#include "FrostPalette.hpp"

extern "C" float sinf(float);
namespace outfit {
inline const Mesh& mesh(bool luigi, Form f) {return meshes[(luigi?2:0)+(f==Propeller)];}

struct Buffer {
    u8* dst;
    const u8* base;
    unsigned size,nativeSize,stride;
    void set(const Stream& s) {dynamicgfx::upload(dst,size,s.bytes,s.length,stride);}
    void restore() {dynamicgfx::upload(dst,size,base,nativeSize,stride);}
};

struct Wardrobe {
    Form worn;
    const u8* source;
    Buffer slot[7];
    bool luigi;
    const Mesh* geometry;
    bool spinQueued;
    unsigned spinAngle;

    bool identify(MarioModel* model) {
        if(!model || !model->modelResource)return false;
        auto* data=model->modelResource->binaryData;
        if(!dynamicgfx::linear(data,16))return false;
        auto* b=reinterpret_cast<const u32*>(data);
        if(b[0]!=0x58464743 || (b[3]!=317312 && b[3]!=356096))return false;
        luigi=b[3]==356096;
        const auto& live=dynamicgfx::backing[luigi];
        if(!dynamicgfx::linear(data,b[3]) || !live.matches(b,luigi) || live.worn>Propeller)return false;
        for(int j=0;j<7;++j) {
            auto& info=dynamicgfx::parts[j];
            slot[j]={live.memory+info.offset,live.original[j],b[info.length/4],dynamicgfx::nativeLength[luigi][j],j==0?40u:j==2?36u:0u};
        }
        // Course and map have separate rigs, but share live player buffers.
        // Rebind from the buffer even if the allocator reused this address.
        source=data;
        worn=Form(live.worn);
        geometry=suit(worn)?&mesh(luigi,worn):nullptr;
        return true;
    }
    void equip(PlayerObject* p,Form next) {dress(p->modelMgr.model,next);}
    void dress(MarioModel* model,Form next) {
        if(next==worn && next==Plain && !dynamicgfx::backing[0].worn && !dynamicgfx::backing[1].worn)return;
        if(!identify(model)) {
            spinQueued=false;
            source=nullptr;geometry=nullptr;worn=Plain;
            return;
        }
        if(next==worn)return;
        spinQueued=false;
        dynamicgfx::finishDraws();
        if(suit(next)) {
            geometry=&mesh(luigi,next);
            // Commit vertices before making the new draw indices visible.
            slot[0].set(geometry->stream[0]);slot[2].set(geometry->stream[2]);
            slot[1].set(geometry->stream[1]);slot[3].set(geometry->stream[3]);
            // Hide only the two native hat submeshes. The replacement head
            // shares the suit draw and the second mesh still blinks.
            slot[4].set({nullptr,0});slot[5].set({nullptr,0});
            slot[6].set(geometry->stream[4]);
        } else {
            if(geometry) {
                // Retire long suit index lists before shrinking the mesh.
                slot[1].restore();slot[3].restore();
                slot[0].restore();slot[2].restore();
                slot[4].restore();slot[5].restore();
            }
            geometry=nullptr;
            slot[6].restore();
            if(next==Ice)frost::apply(source,slot[6].base,slot[6].dst);
        }
        worn=next;
        dynamicgfx::backing[luigi].worn=unsigned(next);
    }
    void rotor(unsigned angle) {
        spinQueued=worn==Propeller;
        spinAngle=angle;
    }
    void commitRotor() {
        if(!spinQueued)return;
        spinQueued=false;
        const unsigned angle=spinAngle;
        if(worn!=Propeller || !geometry || !source || source!=dynamicgfx::backing[luigi].file || dynamicgfx::backing[luigi].worn!=Propeller || slot[0].dst!=dynamicgfx::backing[luigi].memory ||
           !dynamicgfx::linear(slot[0].dst,slot[0].size) || geometry->stream[0].length>slot[0].size)return;
        auto* a=reinterpret_cast<const float*>(geometry->stream[0].bytes);
        auto* d=reinterpret_cast<float*>(slot[0].dst);
        float phase=(angle&65535)*(.00009587379924f);
        float sn=sinf(phase),cs=sinf(phase+1.5707963268f);
        const auto* center=geometry->pivot;
        // Conjugate a local-Y blade spin by the Wii rotor's -15 degree tilt.
        constexpr float c=.965925826f,s=.258819045f;
        for(unsigned n=geometry->blade*10;n<geometry->stream[0].length/4;n+=10) {
            for(int v=0;v<6;v+=3) {
                int j=n+v;
                float x=a[j],y=a[j+1],z=a[j+2];
                if(!v){x-=center[0];y-=center[1];z-=center[2];}
                float lx=c*x-s*y,ly=s*x+c*y;
                float u=cs*lx+sn*z,w=-sn*lx+cs*z;
                d[j]=c*u+s*ly+(v?0:center[0]);
                d[j+1]=c*ly-s*u+(v?0:center[1]);
                d[j+2]=w+(v?0:center[2]);
            }
        }
    }
    void fit(MarioModel& rig,SkeletalModelWrapper& body) const {
        if(!geometry || rig.curPowerupId!=Powerup::cFire)return;
        for(int j=0;j<15;++j) {
            int bone=rig.boneIdxs[7+j];
            if(bone<0 || bone>=22)continue;
            Mtx34 mat;
            body.getBoneLocalTransformMatrix(mat,bone);
            auto* offset=geometry->offset[j];
            if(j==0) {
                if(worn==Penguin)mat.rows[1][3]-=luigi?3.4f:3.06f;
            } else for(int i=0;i<3;++i)mat.rows[i][3]=offset[i];
            body.setBoneLocalTransformMatrix(bone,mat);
        }
    }
};
}
