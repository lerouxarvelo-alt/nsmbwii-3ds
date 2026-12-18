"""Install Wii 9-7's frozen tiles into a disposable campaign overlay."""
from argparse import ArgumentParser
from pathlib import Path
from shutil import copyfile

if __package__:
    from . import thaw_assets
else:
    import thaw_assets

HERE = Path(__file__).resolve().parent
HEADERS = ("WiiThaw.hpp", "WiiThawGame.hpp")


def patch(code):
    if '#include "WiiThawGame.hpp"' in code:
        return code
    hooks = (
        ('#include "WiiTerrain.hpp"', '#include "WiiTerrain.hpp"\n#include "WiiThawGame.hpp"'),
        ("nativeBud.clear();", "wii_thaw::clear();\n    nativeBud.clear();"),
        ("auto now=contact(p);", "auto now=contact(p);\n    wii_thaw::tick(p);"),
    )
    for needle, replacement in hooks:
        if code.count(needle) != 1:
            raise ValueError("Expected one 9-7 integration point at " + repr(needle))
        code = code.replace(needle, replacement)
    return code


def apply(source, romfs):
    source = Path(source)
    main = source/"NSMB2.cpp"
    code = patch(main.read_text())
    thaw_assets.install(romfs)
    for filename in HEADERS:
        copyfile(HERE/filename, source/filename)
    main.write_text(code)


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("romfs", type=Path)
    args = parser.parse_args()
    apply(args.source, args.romfs)
