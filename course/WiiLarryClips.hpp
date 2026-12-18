#pragma once
#include "JointFrame.hpp"
#include "WiiLarryData.hpp"

// 01-Tower uses the stage model's native pose palette. No additional
// actor, model or detached prop is created. All interpolation is local.
namespace larry_clips {
enum : unsigned {
    Off, Falling, KnockedDown, StandingUp, PreJump, Leaving, Hit, Squashed,
    StartTaunt, HoldTaunt, Taunt, EndTaunt, Idle
};
enum : unsigned {
    Wait=0x605acc, Drop=0x605af0, Watch=0x605b14, Roar=0x605b38, Ready=0x605b5c
};

struct Intro {
    unsigned actor, previous, tick, clip;
    float frame;

    bool advance(unsigned id,unsigned state) {
        const bool first=id!=actor || state!=previous;
        actor=id;
        previous=state;
        tick=first ? 0 : tick+1;
        switch(state) {
        case Wait:
            clip=Idle;
            // The pose remains still while the iris opens.
            frame=0.f;
            break;
        case Drop:
            clip=StartTaunt;
            frame=0;
            break;
        case Watch:
            clip=tick<63 ? StartTaunt : HoldTaunt;
            frame=float(tick<63 ? tick : (tick-63)%17);
            break;
        case Roar:
            clip=Taunt;
            frame=float(tick);
            break;
        case Ready:
            clip=EndTaunt;
            frame=float(tick%40);
            break;
        default:
            clip=Off;
            frame=0;
        }
        return first;
    }
};

template<class Matrix>
static void joint(const poses::JointFrame& sample,unsigned j,Matrix& m) {
    sample.rotate(j,m);
    for(unsigned i=0;i<3;++i)
        m.rows[i][3]=(j ? float(offsets[j][i]) : sample.scalar(84+i))*(1.f/1024);
}

#ifndef HOST_LARRY_CLIPS
static Intro intro;
static bool match(ActorBase* a) {
    auto* stage=(campaign::levelKey()==0x116u
#if TWIN_LARRY_BLOCKS
                 || campaign::levelKey()==0x118u
#endif
                ) ? StageInfo::instance() : nullptr;
    return stage && stage->area==1 && a && a->profileId==ProfileId::Larry &&
        *reinterpret_cast<const u32*>(a)==0x005c4078u;
}

static int dispatch(ActorBase* a) {
#if TWIN_LARRY_RETREAT
    return larry_retreat::execute(a);
#else
    return reinterpret_cast<int(*)(ActorBase*)>(0x0022fe68)(a);
#endif
}

mw_bl(0x003b97b4)
int update(ActorBase* a) {
    if(!match(a)) {
        intro.clip=Off;
        intro.previous=0;
        return dispatch(a);
    }
    auto* boss=static_cast<ActorMultiState*>(a);
    unsigned state=u32(boss->getCurrentStateID());
    // In Gold the actor waits above the camera until a castle trigger
    // drops him. The tower actor is already watching on the platform.
    if(state==Drop) {
        a->position.y=-496.f;
        a->speed.y=0.f;
        boss->changeState(*reinterpret_cast<const StateID*>(Watch));
        state=u32(boss->getCurrentStateID());
    }
    const bool first=intro.advance(a->getId().getValue(),state);
    unsigned duration=64;
#if TWIN_LARRY_BLOCKS
    if(larry_floor::active()) {
        duration=castle_larry::watch;
        if(state==Watch) {
            castle_larry::begin();
            if(intro.tick<duration-64) {
                intro.clip=Idle;
                intro.frame=float(intro.tick%40);
            } else {
                intro.clip=StartTaunt;
                intro.frame=float(intro.tick-(duration-64));
            }
        } else if(state!=Wait && state!=Drop && state!=Roar && state!=Ready) {
            castle_larry::fight();
            if(!campaign::at<u32>(a,0x1060))larry_floor::settle();
        }
    }
#endif
    if(first && state==Watch)campaign::at<u16>(a,0x104c)=duration;
    if(first && state==Ready)campaign::at<u16>(a,0x104c)=33;
    int result=dispatch(a);
    if(state==Wait || state==Drop) {
        a->position.y=-496.f;
        a->speed.y=0.f;
    }
    return result;
}

// The two sites bracket the calculation of the same actor's model.
// Cache numbers only. Never hold course-owned pointers between callbacks.
static unsigned requested;
static float requestedTime;
mw_pre(0x003b8320)
void pose(ActorBase* a) {
    requested=Off;
    if(!match(a))return;
    const auto state=u32(static_cast<ActorMultiState*>(a)->getCurrentStateID());
    // Gold hides the castle actor on every wait step at 0x22cfcc.
    // Its draw matrix is prepared before the enclosing execute returns.
    if(state==Wait || state==Drop)a->position.y=-496.f;
    unsigned clip=state==Wait ? Idle : Off;
    float frame=0.f;
    if(intro.clip && intro.actor==a->getId().getValue()) {
        clip=intro.clip;
        frame=intro.frame;
    }
#if TWIN_LARRY_RETREAT
    larry_retreat::pose(a,&clip,&frame);
#endif
    if(!clip || clip>sizeof(tracks)/sizeof(tracks[0]))return;
    requested=clip;
    requestedTime=frame;
}

// Gold's animated model virtual evaluates all animation groups at 28a85c
// and then calls the base Model::update. Install local transforms in this
// interval so native evaluation cannot overwrite the authored joints.
mw_bl(0x003b83c4)
void finish(Model* model,void (*original)(Model*)) {
    const unsigned clip=requested;
    requested=Off;
#if TWIN_DEBUG
    static unsigned lastClip;
    if(lastClip!=clip) {
        campaign::trace("Larry draw",clip,u32(original),model ? u32(*reinterpret_cast<u32*>(model)) : 0);
        lastClip=clip;
    }
#endif
    if(!clip || !model || u32(original)!=0x0028a838u || campaign::at<u8>(model,0x34))
        return original(model);
    auto* body=model->getGfxWrapper();
    if(!body || !body->getModel())return original(model);
    body->evaluateAnims();
    poses::JointFrame sample(tracks[clip-1],requestedTime);
    for(unsigned j=0;j<21;++j) {
        Mtx34 mat;
        joint(sample,j,mat);
        body->setBoneLocalTransformMatrix(j+1,mat);
    }
    reinterpret_cast<void(*)(Model*)>(0x0024b5dc)(model);
}
#endif
}
