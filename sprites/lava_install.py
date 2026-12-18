"""Optional Wii lava jets for 8-1, 8-5, 8-7, and 9-6."""
import argparse
from pathlib import Path
from shutil import copyfile

if __package__:
    from . import lava_assets
    from .rider_config import HERE, OUTPUT
else:
    import lava_assets
    from rider_config import HERE, OUTPUT

HEADERS = ("WiiItem.hpp", "WiiLavaJet.hpp", "WiiLavaJetGame.hpp")


def patch(text):
    if '#include "WiiLavaJetGame.hpp"' in text:
        return text
    hooks = (
        ('#include "WiiTerrain.hpp"', '#include "WiiTerrain.hpp"\n#include "WiiLavaJetGame.hpp"'),
        ('void iceDraw() {', 'void iceDraw() {\n    wii_lava::draw(session && !scripted,game.z);'),
        ('nativeBud.clear();', 'wii_lava::clear();\n    nativeBud.clear();'),
        ('auto now=contact(p);', 'auto now=contact(p);\n    wii_lava::tick(p,now);'),
        ('ResourceMgr::loadCourseMergedModelResources();',
         'wii_lava::fetch(resources);\n    ResourceMgr::loadCourseMergedModelResources();'),
        ('if(draw) { draw->~SimpleRenderer();',
         'wii_lava::unload(ResourceMgr::instance);\n    if(draw) { draw->~SimpleRenderer();'),
        ('return reinterpret_cast<u32(*)(void*,u32)>(0x00542654)(start,bytes);',
         '''if(wii_lava::pending) {
        dynamicgfx::finishDraws();
        wii_lava::commit();
    }
    return reinterpret_cast<u32(*)(void*,u32)>(0x00542654)(start,bytes);'''),
    )
    for before, after in hooks:
        if text.count(after) == 1:
            continue
        if text.count(before) != 1:
            raise ValueError("Expected one lava jet hook at " + repr(before))
        text = text.replace(before, after)
    return text


def apply(source, romfs, generated=OUTPUT):
    source, generated = Path(source), Path(generated)
    main = source / "NSMB2.cpp"
    code = patch(main.read_text())
    for filename in HEADERS:
        copyfile(HERE / filename, source / filename)
    copyfile(generated / "WiiLavaJetData.hpp", source / "WiiLavaJetData.hpp")
    lava_assets.install(romfs, generated)
    main.write_text(code)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("romfs", type=Path)
    parser.add_argument("--generated", type=Path, default=OUTPUT)
    args = parser.parse_args()
    apply(args.source, args.romfs, args.generated)
