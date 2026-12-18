#pragma once
// Experimental single-player binding. Targets the US Gold symbol map only.
// No ROM contents, original models, or changes to on-disk player/save enums.
#include "course/CourseActorMgr.h"
#include "gfx/M2d.h"
#include "course/TileMgr.h"
#include "course/BgScrollMgr.h"
#include "course/ProfileId.h"
#include "actors/ScoreMgr.h"
#include "player/PlayerMgr.h"
#include "collider/RectCollider.h"
#include "effect/EffectId.h"
#include "sound/SoundId.h"
#include "sys/Common.h"
#include "sead/basis/seadNew.h"
#include "sead/heap/seadHeapMgr.h"
#include "QuadStorage.hpp"
#include "IceCore.hpp"
#if TWIN_CUBES
#include "course/TileLayer.h"
#include "WiiCube.hpp"
#if TWIN_POW_BLOCKS
#include "course/QuakeMgr.h"
#include "WiiPow.hpp"
#endif
#endif
#include "CarryPose.hpp"
#include "Terrain.hpp"
#include "course/ActorCoinMgr.h"
#include "FrozenPose.hpp"
#include "IceArt.hpp"
#include "ShotArt.hpp"
#include "IceBloom.hpp"
#include "FreezeRules.hpp"
#include "SuitPose.hpp"
#include "SuitAudio.hpp"
#include "WiiPickup.hpp"
#include "scene/ScCourse.h"
#include "scene/ScCourseSelect.h"
#include "item/ItemMgr.h"
#include "Reserve.hpp"
#include "Input.hpp"
#include "PickerLayout.hpp"
#include "Extensions.hpp"
#if TWIN_AMBIENT
#include "WiiAmbientSounds.hpp"
#endif
#if TWIN_RESCUE || TWIN_EXCLUSIVES
#include "course/BsArea.h"
#endif
#if TWIN_MAP
#include "Campaign.hpp"
#if TWIN_TOWERS
#include "course/Course.h"
#include "course/ProfileId.h"
#include "Tower.hpp"
#if TWIN_LARRY_BLOCKS
#include "WiiLarryFloor.hpp"
#include "CastleLarry.hpp"
#endif
#if TWIN_LARRY_RETREAT
#include "WiiLarryRetreat.hpp"
#endif
#if TWIN_LARRY_CLIPS
#include "WiiLarryClips.hpp"
#endif
#if TWIN_LARRY_SHOTS
#include "WiiLarryShots.hpp"
#endif
#if TWIN_LARRY_SHELL
#include "WiiLarryShell.hpp"
#endif
#if TWIN_BOSS_OUTROS
#include "BossOutro.hpp"
#endif
#endif
#if TWIN_BACKDROPS
#include "Weather.hpp"
#endif
#else
namespace campaign {
static constexpr bool wii=false;
static bool anyItem(){return TWIN_PICKER;}
static unsigned levelKey(){return 0;}
}
#endif
#if TWIN_MUSIC
#include "WiiMusic.hpp"
#endif
#if TWIN_PANELS || TWIN_BLAST
#include "HouseGame.hpp"
#endif
#if TWIN_FRIENDS
#include "course/CourseTimer.h"
#endif
#if TWIN_COMPANIONS || TWIN_FRIENDS
#include "PartnerCarry.hpp"
#endif
#if TWIN_CREDITS
#include "CreditGame.hpp"
#endif
#if TWIN_BLASTERS
#include "WiiBlasterGame.hpp"
#endif
#if TWIN_THAW
#include "WiiThawGame.hpp"
#endif
#if TWIN_MIST
#include "WiiMistGame.hpp"
#endif
#if TWIN_TERRAIN
#if TWIN_STORM
#include "WiiStormGame.hpp"
#endif
#if TWIN_WATER_BALLS
#include "WiiBubbleGame.hpp"
#endif
#include "WiiTerrain.hpp"
#if TWIN_CLOUD_BLOCKS
#include "WiiCloudGame.hpp"
#endif
#if TWIN_FLYING_LIFTS
#include "WiiFlyingGame.hpp"
#endif
#if TWIN_PIPES
#include "WiiPipeGame.hpp"
#endif
#if TWIN_TOWER_BLOCKS
#include "WiiTowerBlocks.hpp"
#endif
#if TWIN_OBJPOL_DRAW
#include "ObjPolDraw.hpp"
#endif
#if TWIN_GEYSERS
#include "WiiGeyserGame.hpp"
#endif
#if TWIN_PALMS
#include "WiiPalmGame.hpp"
#endif
#if TWIN_GEYSERS || TWIN_PALMS
#include "WiiLiftDispatch.hpp"
#endif
#if TWIN_LAVA_JETS
#include "WiiLavaJetGame.hpp"
#endif
#if TWIN_REMOTE_LIFTS
#include "WiiRemoteGame.hpp"
#endif
#endif

#if TWIN_RAIL_CARGO
#include "WiiCargoGame.hpp"
#endif
#if TWIN_SEA_ENEMIES
#include "WiiSeaGame.hpp"
#endif
#if TWIN_SEA_BUBBLES
#include "WiiSeaFoamGame.hpp"
#endif
#if TWIN_REEF_STAR
#include "WiiReefStarGame.hpp"
#endif
