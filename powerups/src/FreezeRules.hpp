#pragma once
#include "IceCore.hpp"
#include "course/ProfileId.h"

namespace ice {
// Only actual target actors are included. Spawn controllers, group parents,
// detached debris, linked boss hazards and pickups do not become platforms.
inline bool classify(unsigned profile,Kind& k) {
    using namespace ProfileId;
    switch(profile) {
    case Kuribo: case KuriboBone: case BeansKuribo: case Nokonoko:
    case Karon: case Met: case Togezo: case ReverseTogezo: case TogeMet:
    case Bomhei: case HammerBros: case BoomerangBros: case FireBros: case Gamaguchi:
        k=Kind::Walk;break;
    case PataKuribo: case Patapata: case PatapataRot: case ParaBomhei:
    case NetNokonokoLR: case NetNokonokoUD: case Basabasa: case Crow:
    case JugemBody: case Keronpa: case Gasagoso:
        k=Kind::Fly;break;
    case Killer: case SearchKiller:
        k=Kind::Bill;break;
    case HimanBros: case KuriboTower:
        k=Kind::Large;break;
    case JimenPakkun: case JimenBonePakkun: case JimenFirePakkun:
    case DokanPakkunUp: case DokanPakkunDown: case DokanPakkunLeft: case DokanPakkunRight:
    case DokanFirePakkunUp: case DokanFirePakkunDown: case DokanFirePakkunLeft: case DokanFirePakkunRight:
    case DokanBonePakkunUp: case DokanBonePakkunLeft: case DokanBonePakkunRight:
        k=Kind::Rooted;break;
    case Sanbo:
        k=Kind::Swarm;break;
    case Birikyu: case BirikyuRot: case Chorobon:
        k=Kind::Attached;break;
    case Pukupuku: case PukupukuJump: case PukupukuRot: case PukupukuBig:
    case PukupukuJumpCoin: case PukupukuCoin: case FishBone:
        k=Kind::Swim;break;
    case Togepuku: k=Kind::SpinyFish;break;
    case Unira: case UniraKaiten: case UniraKaitenSync:
        k=Kind::Urchin;break;
    case BigKaron: case JimenBigPakkun: case JimenBigFirePakkun:
    case JimenBigBonePakkun: case Fugumannen: case Gesso: case GessoKodure: case GessoChild:
        k=Kind::Heavy;break;
    case MagnumKiller:k=Kind::Cruise;break;
    case Hanachan: case Wanwan:
        k=Kind::Stun;break;
    case Teresa: case BigTeresa: case TeresaRot:
        k=Kind::Ghost;break;
    case FireSnake: k=Kind::Fire;break;
    case Bubble: case BubbleSync: k=Kind::Geyser;break;
    case FireBallBros: case FireBallPakkun: case FireBallKeronpa:
    case KokoopaMagic: case LarryMagic: case BuiBuiFire: case KoopaFire:
        k=Kind::Quench;break;
    case Dossun: case BigDossun: case Bakubaku: case Battan: case TeresaMega:
    case IggyWanwan: case Koopa: case KoopaBone: case KoopaLast: case KoopaLastBone:
    case Roy: case Wendy: case Morton: case BuiBui: case Iggy: case Ludwig: case Larry: case Lemmy:
    case Garigari: case GarigariBig: case FireBar:
        k=Kind::Immune;break;
    default:return false;
    }
    return true;
}

// Enemy damage shapes often stop below a helmet or wings. Pad to the visible
// size on a per-profile basis. Retain the original foot position on the floor.
inline void fit(unsigned id,Box& b) {
    using namespace ProfileId;
    float r=0,h=0;
    switch(id) {
    case Nokonoko: case Karon: case NetNokonokoLR: case NetNokonokoUD:
        r=9;h=24;break;
    case Patapata: case PatapataRot: r=13;h=27;break;
    case PataKuribo: case ParaBomhei: r=13;h=21;break;
    case Basabasa: r=12;h=19;break;
    case Crow: r=12;b.y-=4;h=19;break;
    case Togezo: case ReverseTogezo: case TogeMet: r=9;h=15;break;
    case Bomhei: r=9;h=20;break;
    case HammerBros: case FireBros: case BoomerangBros: r=13;h=35;break;
    case HimanBros: r=20;h=45;break;
    case BigKaron: r=15;h=39;break;
    case KuriboTower: r=10;break;
    case Sanbo: r=13;h=b.h+5;break;
    case JimenPakkun: case JimenBonePakkun: case JimenFirePakkun:
        r=12;h=b.h+2;break;
    case JimenBigPakkun: case JimenBigFirePakkun: case JimenBigBonePakkun:
        r=24;break;
    case Pukupuku: case PukupukuRot: case PukupukuJump:
    case PukupukuJumpCoin: case PukupukuCoin: case Togepuku:
        r=9;h=15;break;
    case PukupukuBig:r=23;h=43;break;
    case Unira: case UniraKaiten: case UniraKaitenSync:r=17;h=33;break;
    case Gesso: case GessoKodure:r=10;h=24;break;
    case FishBone:r=14;h=17;break;
    default:break;
    }
    b.h=maxf(b.h,h);
    b.r=maxf(b.r,r);
}
}
