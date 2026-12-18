"""Integrate the independent original t51 beams into a generated runtime."""
from pathlib import Path
from shutil import copyfile

if __package__:
    from .rider_config import OUTPUT
    from .beam_assets import KEYS
else:
    from rider_config import OUTPUT
    from beam_assets import KEYS

HERE=Path(__file__).resolve().parent
POINTS=(
    ("Runtime.hpp",'#include "WiiBeamGame.hpp"'),
    ("MapRig.hpp","    wii_beam::fetch(resources);"),
    ("Effects.hpp","    wii_beam::draw();"),
    ("ActorHooks.hpp","    wii_beam::unload(ResourceMgr::instance);"),
    ("Lifecycle.hpp","    wii_beam::clear();"),
    ("PlayerUpdate.hpp","    wii_beam::tick(p);"),
)


def patch(source, *, modules=None):
    edits={}
    for name,line in POINTS:
        path=Path(source)/name if modules is None or name != "Effects.hpp" else Path(modules)/"frost"/name
        text=path.read_text()
        if line in text:
            continue
        anchor="#if TWIN_PIPE_HILLS"
        if text.count(anchor)!=1:
            raise ValueError(f"Expected one installation point for {line} in {name}")
        code="#if TWIN_BEAMS\n"+line+"\n#endif\n"
        edits[path]=text.replace(anchor,code+anchor)
    for path,text in edits.items():
        path.write_text(text)


def apply(source,romfs,generated=OUTPUT):
    source=Path(source)
    for name in ("WiiBeam.hpp","WiiBeamGame.hpp"):
        copyfile(HERE/name,source/name)
    generated=Path(generated)
    copyfile(generated/"WiiBeamData.hpp",source/"WiiBeamData.hpp")
    items=Path(romfs)/"Model/Item"
    items.mkdir(parents=True,exist_ok=True)
    for key in KEYS:
        name=key+".bcres"
        copyfile(generated/name,items/name)
    patch(source)
