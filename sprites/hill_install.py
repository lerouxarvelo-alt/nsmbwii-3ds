"""Install the Wii rolling hill adapter in a generated Gold workspace."""
from pathlib import Path
from shutil import copyfile

if __package__:
    from .rider_config import OUTPUT
else:
    from rider_config import OUTPUT

HERE=Path(__file__).resolve().parent
HEADERS=("WiiCoin.hpp","WiiWheel.hpp","WiiHillGame.hpp")
POINTS=(
    ("SuitHost.hpp",'#include "Runtime.hpp"','#include "WiiHillGame.hpp"',True),
    ("MapRig.hpp","    ResourceMgr::loadCourseMergedModelResources();","    wii_hills::fetch(resources);",False),
    ("Effects.hpp","void iceDraw() {","    wii_hills::draw();",True),
    ("ActorHooks.hpp","    if(draw) { draw->~SimpleRenderer(); painter.clear(); draw=nullptr; }","    wii_hills::unload(ResourceMgr::instance);",False),
    ("PlayerUpdate.hpp","    auto now=contact(p);","    wii_hills::tick(p);",True),
    ("Lifecycle.hpp","    nativeBud.clear();","    wii_hills::clear();",False),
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
        code="#if TWIN_ROLLING_HILLS\n"+line+"\n#endif"
        edits[path]=text.replace(anchor,"\n".join((anchor,code) if after else (code,anchor)))
    for path,text in edits.items():
        path.write_text(text)


def apply(source,romfs,generated=OUTPUT):
    source=Path(source)
    for name in HEADERS:
        copyfile(HERE/name,source/name)
    copyfile(Path(generated)/"WiiCoinData.hpp",source/"WiiCoinData.hpp")
    copyfile(Path(generated)/"WiiHillData.hpp",source/"WiiHillData.hpp")
    items=Path(romfs)/"Model/Item"
    items.mkdir(parents=True,exist_ok=True)
    for model in sorted(Path(generated).glob("WiiHill*.bcres")):
        copyfile(model,items/model.name)
    patch(source)
