"""Shared input locations. A caller may set these before importing any adapter."""
import os
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parent


def directory(name, fallback):
    return Path(os.environ.get(name, fallback)).expanduser().resolve()


POWERUPS = directory("NSMB2_POWERUPS", PROJECT.parent / "nsmb2-wii-powerups")
GOLD = directory("NSMB2_ROMFS", PROJECT / "private" / "RomFS")
OBJECT = directory("NSMBW_OBJECT", PROJECT / "private" / "Object")
WII_SOUND = directory("NSMBW_SOUND", OBJECT.parent / "Sound" / "wii_mj2d_sound.brsar")
OUTPUT = directory("NSMB_DUAL_OUT", HERE) / "rider_build"
TOOLS = POWERUPS / "tools"
