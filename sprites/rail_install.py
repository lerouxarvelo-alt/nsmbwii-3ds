"""Route marked Gold block children to their own native path controller."""
from argparse import ArgumentParser
from pathlib import Path
from shutil import copyfile

HERE = Path(__file__).resolve().parent
HEADERS = ("WiiRailBlocks.hpp",)
HOOKS = (0x002de098,)


def patch_rewards(text):
    """Apply to the generated Rewards.hpp, if block rewards are enabled."""
    if "wii_rail::propeller(" in text:
        return text
    marker = "static outfit::Form find(unsigned key,unsigned area,const Vec3f& pos) {"
    if 'const Vec3f& pos,bool roulette=false)' in text:
        marker = marker.replace("pos)", "pos,bool roulette=false)")
    if text.count(marker) != 1:
        raise ValueError("Expected the Gold block reward lookup")
    return text.replace(marker, marker + """
#if TWIN_RAIL_BLOCKS && TWIN_PROPELLER
    if(wii_rail::propeller(key,area,pos))return outfit::Propeller;
#endif""")


def patch(text):
    if '#include "WiiRailBlocks.hpp"' in text:
        return text
    marker = '#include "WiiTerrain.hpp"'
    if text.count(marker) != 1:
        raise ValueError("Expected one block integration point in NSMB2.cpp")
    return text.replace(marker, marker + """
#ifndef TWIN_RAIL_BLOCKS
#define TWIN_RAIL_BLOCKS 1
#endif
#if TWIN_RAIL_BLOCKS
#include "WiiRailBlocks.hpp"
#endif""")


def apply(source):
    source = Path(source)
    main = source / "NSMB2.cpp"
    code = patch(main.read_text())
    for filename in HEADERS:
        copyfile(HERE / filename, source / filename)
    rewards = source / "Rewards.hpp"
    if rewards.exists():
        rewards.write_text(patch_rewards(rewards.read_text()))
    main.write_text(code)


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    apply(parser.parse_args().source)
