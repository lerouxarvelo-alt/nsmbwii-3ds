#pragma once
#include "course/BgGlobal.h"
#include "course/Course.h"
#include "course/TileLayer.h"
#include "gfx/BgRenderer.h"
#include "gfx/Renderer.h"
#include "SurfaceRuns.hpp"
#if TWIN_TILE_VARIANTS
#include "SurfaceNames.hpp"
#endif

// Gold expands all three bgdat files into tile maps, but only visits L1
// and L2 during ordinary course rendering. L0 uses the same active atlas.
namespace wii_secret {
using Vertex=BgRenderer::TileVertex;
constexpr unsigned capacity=BgRenderer::cMaxTilesPerLayer;

struct Window {
    const void* layer;
    float x,y,r;
};
static Window mask;
static bool varied,miniRoom;

// W1-3 has three pairs of opposing Mini gates. Mario travels behind the
// horizontal pipe. The two coins, hidden 1-Up, six coins and transfer
// controller are all on that rear plane in the source course.
struct MiniTunnel {
    u16 x,width;
    bool swap(bool open) const {
        // Gold reads collision from L1 even on the rear plane. Exchange
        // only the upper pipe row. L0 holds the intact foreground and
        // restores the exact tile IDs on the way out, across page splits.
        auto* base=TileLayer::Layer1;
        auto* cover=*reinterpret_cast<TileLayer**>(0x00619b68);
        if(!base || !cover || width>12)return false;
        u16* dst[12];
        u16 src[12];
        for(unsigned i=0;i<width;++i) {
            const unsigned u=x+i*16;
            u32 a=0,b=0;
            auto* top=cover->getTilePtr(u,720,&a);
            auto* floor=base->getTilePtr(u,720,&b);
            if(!a || !b || !top || !floor || !*top)return false;
            if(*floor && *floor!=*top)return false;
            dst[i]=floor;
            src[i]=*top;
        }
        for(unsigned i=0;i<width;++i)*dst[i]=open?0:src[i];
        return true;
    }
};
static constexpr MiniTunnel gates[]={{784,4},{1168,12},{4080,9}};
static bool isGate(float x) {
    for(const auto& gate:gates)
        if(x>=gate.x && x<gate.x+16*gate.width)return true;
    return false;
}
static void miniLayer(PlayerObject* p,unsigned plane) {
    p->layer=plane;
    p->aCollisionCheck.layer=plane;
    p->collisionCheck1.layer=plane;
    p->collisionCheck2.layer=plane;
    p->collisionCheckA.layer=plane;
    p->collisionCheckB.layer=plane;
}
static void miniPassage(PlayerObject* p,bool first,bool mounted) {
    if(campaign::levelKey()!=0x0103 || p->layer>1)return;
    auto* st=StageInfo::instance();
    if(!st)return;
    static unsigned active;
    static bool awarded;
    if(first){active=0;awarded=false;}
    if(st->area || st->zone) {
        // The hidden warp can carry the player's layer into the next area.
        // The cave uses the ordinary plane. Do not edit its terrain.
        if(p->layer==1)miniLayer(p,0);
        active=0;
        return;
    }
    const float x=p->position.x,foot=-p->position.y;
    const bool mini=p->powerup==Powerup::cMini && !mounted;
    if(!active) {
        if(!mini || foot<=730 || foot>=739)return;
        for(unsigned i=0;i<3;++i) {
            const float left=gates[i].x,right=left+16*gates[i].width;
            if(!((x>left-12 && x<left+8) || (x>right-8 && x<right+12)))continue;
            if(gates[i].swap(true)){
                active=i+1;
                miniLayer(p,1);
            }
            return;
        }
        return;
    }
    const auto& g=gates[active-1];
    const float left=g.x,right=left+16*g.width;
    if(!mini || x<left-12 || x>right+12 || foot<=720 || foot>748) {
        if(!mini && x>left-8 && x<right+8 && foot>720 && foot<749) {
            p->position.y=-720;
            p->speed.y=0;
        }
        g.swap(false);
        active=0;
        miniLayer(p,0);
    } else if(active==2 && !awarded && x>=1252 && x<=1276 && p->layer==1) {
        if(auto* score=ScoreMgr::instance()) {
            score->addScore(Vec3f(1264,-724,p->position.z),ScoreMgr::RewardType::cLives1UP,0,true);
            awarded=true;
        }
    }
}


static bool covered(TileLayer* layer,float x,float y) {
    if(!(x>=0.f && y>=0.f && x<16384.f && y<8192.f))return false;
    auto* tile=layer->getTilePtr(unsigned(x),unsigned(y));
    if(!tile || !(*tile&0x7ff))return false;
    // Sloped roofs occupy the same cells on L1 and L0. Mario's center
    // can intersect the tile's transparent upper half from outside.
    auto* terrain=TileLayer::Layer1;
    auto* floor=terrain?terrain->getTilePtr(unsigned(x),unsigned(y)):nullptr;
    if(!floor)return true;
    // L0 and L1 may have selected different members of the same run.
    if(varied)return surface_runs::backdrop(*tile)!=surface_runs::backdrop(*floor);
    return ((*tile^*floor)&0x7ff)!=0;
}
static void follow(const void* id,TileLayer* layer) {
    auto* mgr=PlayerMgr::instance();
    auto* player=mgr?mgr->getPlayer(0):nullptr;
    if(mask.layer!=id || !player)mask={id,0,0,0};
    if(!player)return;
    const float x=player->position.x,y=-player->position.y-player->height*.5f;
    if(__builtin_fabsf(x-mask.x)>128 || __builtin_fabsf(y-mask.y)>128)mask.r=0;
    if(covered(layer,x,y) || (mask.r>0 && (covered(layer,x-8,y)||covered(layer,x+8,y)))) {
        mask.r+=(65.f-mask.r)*.15f;
    } else {
        mask.r*=.84f;
        if(mask.r<3.f)mask.r=0;
    }
    mask.x=x;
    mask.y=y;
}

// Only converted main tilesets reserve the five optional samples. Native
// rooms and areas with no stage tileset retain ordinary geometric cutouts.
static bool hasSamples(unsigned area) {
    auto* data=CourseData::instance();
    auto* file=data?data->getFile(area):nullptr;
    if(!file || !file->tilesets || file->tilesetsSize<sizeof(Course::TilesetNames))return false;
    auto* n=file->tilesets->stage;
    return n[0]=='M' && n[1]=='_' && n[2]=='W' && n[3]=='C' &&
        unsigned(n[4]-'0')<10 && unsigned(n[5]-'0')<10 && !n[6];
}

static inline float clamp(float t){return t<=0?0:(t>=16?16:t);}
static inline float square(float t){return t*t;}
static inline float reach(float d,float r) {
    const float rem=r*r-d*d;
    return rem>0?__builtin_sqrtf(rem):0;
}

// The texture coordinates use the padded native atlas. Subdivide only
// the foreground tiles intersecting the circular opening. Each chord uses
// the shorter axis of the radial vector to avoid long tangencies.
struct Cut {
    Vertex* dst;
    float x,y,du,dv,u,v,stereo;
    void point(float a,float b) {
        const float z=dst->z;
        *dst++=Vertex{x+a,y-b,z,stereo,u+a*du,v+b*dv};
    }
    void texture(const BgRenderer* bg,unsigned cell) {
        const auto& uv=bg->tileUVs[512+cell];
        u=uv.x;
        v=uv.y+BgRenderer::tileSizeUv.y;
    }
    void strip(bool side,float t,float step,float l0,float h0,float l1,float h1) {
        if(l0==h0 && l1==h1)return;
        if(side) {
            point(l0,t);point(l1,t+step);point(h0,t);point(h1,t+step);
        } else {
            point(t,l0);point(t,h0);point(t+step,l1);point(t+step,h1);
        }
    }
    void around(float dx,float dy,const BgRenderer* soft,unsigned soil=18) {
        const bool side=__builtin_fabsf(dx)>__builtin_fabsf(dy);
        const float a=8.f+(side?dy:dx),b=8.f+(side?dx:dy);
        const int step=soft?8:4;
        const float r=mask.r-(soft?4.f:0.f);
        for(int t=0;t<16;t+=step) {
            float e=reach(a-t,r),f=reach(a-t-step,r);
            if(soft) {
                // Four non-overlapping bands share the source soil's RGB
                // and UVs, and rise from alpha 3 to 12 in ETC1A4.
                for(unsigned k=1;k<=4;++k) {
                    const float g=reach(a-t,r+2*k),h=reach(a-t-step,r+2*k);
                    texture(soft,surface_runs::fade(soil)+k-1);
                    strip(side,t,step,clamp(b-g),clamp(b-e),clamp(b-h),clamp(b-f));
                    strip(side,t,step,clamp(b+e),clamp(b+g),clamp(b+f),clamp(b+h));
                    e=g;
                    f=h;
                }
                texture(soft,soil);
            }
            strip(side,t,step,0,clamp(b-e),0,clamp(b-f));
            strip(side,t,step,clamp(b+e),16,clamp(b+f),16);
        }
    }
};

// Decode only ordinary converted cells. Animated and 3D tiles may use
// independent UVs, so both atlas coordinates must match Gold's own table.
static unsigned cellIndex(const BgRenderer* bg,const Vertex* src) {
    const auto& base=bg->tileUVs[512];
    float x=src[0].u-base.x,y=base.y-src[1].v;
    if(!(x>=0 && x<.5f && y>=0 && y<.5f))return 256;
    unsigned cell=unsigned(x*(1024.f/24.f)+.5f)+21*unsigned(y*(1024.f/24.f)+.5f);
    if(cell>=256 && !(varied && cell>=328 && cell<336))return 256;
    const auto& uv=bg->tileUVs[512+cell];
    if(src[0].u!=uv.x || src[1].v!=uv.y)return 256;
    return varied?surface_runs::source(cell):cell;
}

static void shadow(const BgRenderer* bg,unsigned cell,Cut& c) {
    Cut shade=c;
    // Nine shapes per 24px sample, retaining 2/3 texel of padding on
    // each side. The soil filler has its own full-resolution sample.
    if(cell==18 || (varied && surface_runs::filler(cell)))shade.texture(bg,440);
    else {
        shade.texture(bg,407+cell/9);
        shade.u+=(8.f*(cell%3)-4.f/3.f)/1024.f;
        shade.v-=(8.f*(cell/3%3)-4.f/3.f)/1024.f;
        shade.du/=3;
        shade.dv/=3;
    }
    shade.strip(false,0,16,0,16,0,16);
    c.dst=shade.dst;
}

static unsigned fragment(Vertex* dst,const Vertex* src,unsigned space,const BgRenderer* samples) {
    const float dx=mask.x-src[0].x-8,dy=mask.y+src[0].y-8;
    const float ax=__builtin_fabsf(dx),ay=__builtin_fabsf(dy);
    const float far=square(ax+8)+square(ay+8);
    const float near=square(ax>8?ax-8:0)+square(ay>8?ay-8:0);
    const float rr=mask.r*mask.r;
    if(rr>0 && near<square(mask.r+4)) {
        Cut c{dst,src[0].x,src[0].y,(src[2].u-src[0].u)/16.f,
              (src[1].v-src[0].v)/16.f,src[0].u,src[0].v,src[0].parallax};
        const unsigned cell=samples?cellIndex(samples,src):256;
        // A strip has at most two sides. Two strips with four bands
        // and one opaque exterior use at most 20 quads, plus one shadow.
        if((cell==18 || (varied && surface_runs::filler(cell))) && mask.r>4 && space>=21) {
            shadow(samples,cell,c);
            if(far>square(mask.r-4))c.around(dx,dy,samples,cell);
            return unsigned(c.dst-dst)/4;
        }
        if(near<rr) {
            // The upper pipe row has no solid backdrop while the Mini
            // layer is open. Keep the thin rim and shade its cutaway.
            if(miniRoom && samples && src[0].y==-720 && space>=10 && isGate(src[0].x)) {
                shadow(samples,18,c);
                c.strip(true,0,3,0,16,0,16);
                if(far>rr)c.around(dx,dy,nullptr);
                return unsigned(c.dst-dst)/4;
            }
            if(cell<256 && (space>=9 || far<=rr))shadow(samples,cell,c);
            if(far<=rr)return unsigned(c.dst-dst)/4;
            if(space>=8) {
                c.around(dx,dy,nullptr);
                return unsigned(c.dst-dst)/4;
            }
            if(dx*dx+dy*dy<rr)return 0;
        }
    }
    for(int k=0;k<4;++k) {
        const float z=dst[k].z;
        dst[k]=src[k];
        dst[k].z=z;
    }
    return 1;
}

// The four native groups below are the two green and amber pipe ends,
// stems, horizontal segments and iron junctions. The sea cave instead
// pairs the same green group with the original red pipe samples.
static bool pipeSamples() {
    const auto key=campaign::levelKey();
    if(key!=0x0101 && key!=0x0103 && key!=0x0104)return false;
    auto* stage=StageInfo::instance();
    if(!stage || stage->area>=2 || !hasSamples(stage->area))return false;
    auto* n=CourseData::instance()->getFile(stage->area)->tilesets->standard;
    auto* expected=(stage->area && key!=0x0104)?"J_Chika":"J_Kihon";
    for(unsigned k=0;k<8;++k)if(n[k]!=expected[k])return false;
    return true;
}

static void foreground(BgRenderer* bg);
static void nativeTerrain(BgRenderer* bg) {
    if(!pipeSamples()) {
        bg->draw();
        foreground(bg);
        return;
    }
    static constexpr unsigned char meadow[]={
        95,96,97,98,107,108,109,110,116,117,118,119,
        125,126,127,128,129,130,131,132,133,134,135,136,
        171,172,182,183
    };
    static constexpr unsigned char reef[]={
        95,96,99,100,107,108,111,112,116,117,120,121,
        125,126,127,143,144,145,131,132,133,153,154,155,
        171,172,182,183
    };
    static_assert(sizeof(meadow)==sizeof(reef),"Mismatched pipe sample ranges");
    const auto& cells=(campaign::levelKey()==0x0104 && StageInfo::instance()->area)
        ? reef : meadow;
    // Only redirect UV lookup while Gold records these vertices. Keep
    // its pipe IDs, behavior words, lighting, placement and animation.
    float uv[sizeof(cells)][2];
    unsigned short front[sizeof(cells)];
    for(unsigned k=0;k<sizeof(cells);++k) {
        auto& terrain=bg->tileUVs[cells[k]];
        const auto& sample=bg->tileUVs[512+379+k];
        front[k]=bg->overlay3DId[cells[k]];
        bg->overlay3DId[cells[k]]=0;
        uv[k][0]=terrain.x;
        uv[k][1]=terrain.y;
        terrain.x=sample.x;
        terrain.y=sample.y;
    }
    bg->draw();
    // Include the W1-3 pipe covers in this transient remap.
    if(campaign::levelKey()==0x0103)foreground(bg);
    for(unsigned k=0;k<sizeof(cells);++k) {
        auto& terrain=bg->tileUVs[cells[k]];
        bg->overlay3DId[cells[k]]=front[k];
        terrain.x=uv[k][0];
        terrain.y=uv[k][1];
    }
    if(campaign::levelKey()!=0x0103)foreground(bg);
}

static void foreground(BgRenderer* bg) {
    auto* stage=StageInfo::instance();
    auto* data=BgGlobal::instance();
    auto* renderer=Renderer::instance();
    if(!campaign::levelKey() || !stage || stage->area>=4 || !data || !renderer ||
       bg->bufferIdx>=BgRenderer::cNumBufferSlots) {
        mask={};
        return;
    }
    // BgGlobal's own file selector is also used for L1 and L2.
    auto* file=reinterpret_cast<const void*(*)(BgGlobal*,unsigned,unsigned)>
        (0x004016a4)(data,stage->area,2);
    auto* layer=*reinterpret_cast<TileLayer**>(0x00619b68);
    if(!file || !layer){mask={};return;}
    varied=false;
    miniRoom=campaign::levelKey()==0x0103 && stage->area==0;
#if TWIN_TILE_VARIANTS
    if(hasSamples(stage->area)){
        auto* n=CourseData::instance()->getFile(stage->area)->tilesets->stage;
        const unsigned alias=10u*(n[4]-'0')+(n[5]-'0');
        varied=surface_runs::enabled[alias]!=0;
    }
#endif
    follow(file,layer);

    // Record L0 in the still-unused portion of the original renderer's
    // paired vertex buffer. Preserve all earlier L2/3D geometry.
    const unsigned start=bg->layerTileCounts[2];
    unsigned out=bg->layerTileCounts[3];
    if(start>=capacity || out>=capacity)return;
    auto* view=const_cast<sead::BoundBox2f*>(&renderer->viewRect());
    bg->drawTileLayer(view,2);
    const auto last=bg->layerTileCounts[2];
    bg->layerTileCounts[2]=start;
    if(last>capacity || last<=start)return;
    auto* src=bg->tileVertices[bg->bufferIdx][2];
    auto* dst=bg->tileVertices[bg->bufferIdx][3];
    const auto* samples=mask.r>0 && hasSamples(stage->area)?bg:nullptr;
    for(unsigned i=start;i<last && out<capacity;++i) {
        const auto remain=last-i-1;
        const auto avail=capacity-out;
        out+=fragment(dst+4*out,src+4*i,avail>remain?avail-remain:1,samples);
    }
    bg->layerTileCounts[3]=out;
    if(out)bg->layerHasTiles[3]=1;
}
} // namespace wii_secret

mw_bl(0x003ceaf0)
void twinForeground(BgRenderer* bg) {
    wii_secret::nativeTerrain(bg);
}
