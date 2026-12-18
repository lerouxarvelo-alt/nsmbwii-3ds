"""Install only after coin_install.apply. Requires the same stage data."""
from pathlib import Path
from shutil import copyfile

if __package__:
    from .rider_config import OUTPUT
else:
    from rider_config import OUTPUT

HERE=Path(__file__).resolve().parent
HEADERS=("WiiBolt.hpp","WiiBoltGame.hpp")
POINTS=(
    ("SuitHost.hpp",'#include "WiiCoinGame.hpp"','#include "WiiBoltGame.hpp"',False),
    ("MapRig.hpp","    ResourceMgr::loadCourseMergedModelResources();","    wii_bolts::fetch(resources);",False),
    ("Effects.hpp","void iceDraw() {","    wii_bolts::draw(session,game.z);",True),
    ("ActorHooks.hpp","    if(draw) { draw->~SimpleRenderer(); painter.clear(); draw=nullptr; }","    wii_bolts::unload(ResourceMgr::instance);",False),
    ("PlayerUpdate.hpp","    wii_coins::tick(p);","    wii_bolts::tick(p);",False),
    ("PlayerUpdate.hpp","    wardrobe.rotor(moves.rotor);\n    if(moves.event==outfit::Launch","    wii_bolts::pose(p,moves);",False),
    ("Controls.hpp","    auto c=contact(p);","    if(wii_bolts::controlsFor(keys,p,c,moves))return;",True),
    ("Lifecycle.hpp","    nativeBud.clear();","    wii_bolts::clear();",False),
    ("WiiCoinGame.hpp","        Point at={};","        if(spec.mode==6)at.y=wii_bolts::coin(spec.owner);",True),
)


def patch(source):
    edits={}
    for name,anchor,line,after in POINTS:
        path=Path(source)/name
        text=edits.get(path,path.read_text())
        if line in text:
            continue
        if text.count(anchor)!=1:
            raise ValueError(f"Expected one anchor in {name} for {line}")
        code="#if TWIN_BOLT_MUSHROOMS\n"+line+"\n#endif"
        edits[path]=text.replace(anchor,"\n".join((anchor,code) if after else (code,anchor)))
    for path,text in edits.items():
        path.write_text(text)


def apply(source,romfs,generated=OUTPUT):
    source=Path(source)
    if not (source/"WiiCoinGame.hpp").is_file():
        raise ValueError("Enable TWIN_COIN_MOTION and install its hooks first")
    for name in HEADERS:
        copyfile(HERE/name,source/name)
    copyfile(Path(generated)/"WiiBoltData.hpp",source/"WiiBoltData.hpp")
    items=Path(romfs)/"Model/Item"
    items.mkdir(parents=True,exist_ok=True)
    for name in ("WiiBoltCap","WiiBoltStem","WiiBolt"):
        copyfile(Path(generated)/(name+".bcres"),items/(name+".bcres"))
    patch(source)
