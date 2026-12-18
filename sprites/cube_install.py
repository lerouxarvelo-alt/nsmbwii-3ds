"""Attach Wii's loose ice cubes to the existing Power-Ups ice simulation."""
from pathlib import Path
from shutil import copyfile

HERE = Path(__file__).resolve().parent
HEADERS = ("WiiCube.hpp", "WiiCubeGame.hpp")


def patch(text):
    for needle, replace in (
        ('#include "IceCore.hpp"', '#include "IceCore.hpp"\n#include "course/TileLayer.h"\n#include "WiiCube.hpp"'),
        ('static Game game;', '#include "WiiCubeGame.hpp"\nstatic CubeGame game;'),
        ('sim.clear(game);', 'sim.clear(game);\n    game.pile={};'),
        ('sim.tick(game,in);', 'game.cubes(in,now.head,moves.sliding());\n    sim.tick(game,in);'),
    ):
        if text.count(replace) == 1:
            continue
        if text.count(needle) != 1:
            raise ValueError("Expected one ice cube hook at " + repr(needle))
        text = text.replace(needle, replace)
    return text


def apply(source):
    source = Path(source)
    main = source / "NSMB2.cpp"
    code = patch(main.read_text())
    for filename in HEADERS:
        copyfile(HERE / filename, source / filename)
    main.write_text(code)


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="Disposable NSMB2.cpp build folder")
    apply(parser.parse_args().source)
