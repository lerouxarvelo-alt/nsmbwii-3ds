"""Install 2-4's wind into a campaign build copy. Terrain must be present."""
import argparse
from pathlib import Path
from shutil import copyfile

if __package__:
    from .rider_config import HERE, OUTPUT
else:
    from rider_config import HERE, OUTPUT


def patch(text):
    hooks = (
        ('#include "WiiTerrain.hpp"', '#include "WiiStormGame.hpp"\n#include "WiiTerrain.hpp"'),
        ('wii_terrain::apply(p,now);', 'wii_terrain::apply(p,now);\n    wii_storm::tick(p,now);'),
        ('void iceDraw() {', 'void iceDraw() {\n    wii_storm::scene.draw(session && !scripted,game.z);'),
        ('void iceCourseExit() {', 'void iceCourseExit() {\n    wii_storm::scene.clear();'),
        ('nativeBud.clear();', 'nativeBud.clear();\n    wii_storm::reset();'),
    )
    for before, after in hooks:
        if text.count(after) == 1:
            continue
        if text.count(before) != 1:
            raise ValueError("Expected one wind hook at " + repr(before))
        text = text.replace(before, after)
    return text


def apply(source, generated=OUTPUT):
    source = Path(source)
    main = source / "NSMB2.cpp"
    code = patch(main.read_text())
    for name in ("WiiStorm.hpp", "WiiStormGame.hpp"):
        copyfile(HERE / name, source / name)
    copyfile(Path(generated) / "WiiStormData.hpp", source / "WiiStormData.hpp")
    main.write_text(code)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--generated", type=Path, default=OUTPUT)
    args = parser.parse_args()
    apply(args.source, args.generated)
