"""Optional winged lifts for 5-5 and 7-6, independent of mount installation."""
import argparse
from pathlib import Path
from shutil import copyfile

if __package__:
    from .rider_config import HERE, OUTPUT
else:
    from rider_config import HERE, OUTPUT

HEADERS = ("WiiItem.hpp", "WiiFlying.hpp", "WiiFlyingGame.hpp")


def patch(text):
    if '#include "WiiFlyingGame.hpp"' in text:
        return text
    hooks = (
        ('#include "WiiTerrain.hpp"', '#include "WiiTerrain.hpp"\n#include "WiiFlyingGame.hpp"'),
        ('nativeBud.clear();', 'wii_flying::clear();\n    nativeBud.clear();'),
        ('auto now=contact(p);', 'auto now=contact(p);\n    wii_flying::tick(p);'),
        ('ResourceMgr::loadCourseMergedModelResources();',
         'wii_flying::fetch(resources);\n    ResourceMgr::loadCourseMergedModelResources();'),
        ('if(draw) { draw->~SimpleRenderer();',
         'wii_flying::unload(ResourceMgr::instance);\n    if(draw) { draw->~SimpleRenderer();'),
        ('return reinterpret_cast<u32(*)(void*,u32)>(0x00542654)(start,bytes);',
         '''if(wii_flying::pending) {
        dynamicgfx::finishDraws();
        wii_flying::commit();
    }
    return reinterpret_cast<u32(*)(void*,u32)>(0x00542654)(start,bytes);'''),
    )
    for before, after in hooks:
        if text.count(after) == 1:
            continue
        if text.count(before) != 1:
            raise ValueError("Expected one flying lift hook at " + repr(before))
        text = text.replace(before, after)
    return text


def apply(source, romfs, generated=OUTPUT):
    source, generated = Path(source), Path(generated)
    main = source / "NSMB2.cpp"
    code = patch(main.read_text())
    for filename in HEADERS:
        copyfile(HERE / filename, source / filename)
    copyfile(generated / "WiiFlyingData.hpp", source / "WiiFlyingData.hpp")
    items = Path(romfs) / "Model/Item"
    items.mkdir(parents=True, exist_ok=True)
    for name in ("WiiWing.bcres", "WiiHeavy.bcres", "WiiRay.bcres"):
        copyfile(generated / name, items / name)
    main.write_text(code)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("romfs", type=Path)
    parser.add_argument("--generated", type=Path, default=OUTPUT)
    args = parser.parse_args()
    apply(args.source, args.romfs, args.generated)
