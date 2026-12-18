"""Enable forward/reverse controls for the two native path lifts in 8-5."""
from argparse import ArgumentParser
from pathlib import Path
from shutil import copyfile

HERE = Path(__file__).resolve().parent
HEADERS = ("WiiRemote.hpp","WiiRemoteGame.hpp")
HOOKS = (0x0029b37c,)


def patch(text):
    if '#include "WiiRemoteGame.hpp"' in text:
        return text
    hooks = (
        ('#include "WiiTerrain.hpp"', '#include "WiiTerrain.hpp"\n#include "WiiRemoteGame.hpp"'),
        ('nativeBud.clear();', 'wii_remote::clear();\n    nativeBud.clear();'),
    )
    for before, after in hooks:
        if text.count(before) != 1:
            raise ValueError("Expected one trolley integration point at " + repr(before))
        text = text.replace(before,after)
    return text


def apply(source):
    source = Path(source)
    main = source / "NSMB2.cpp"
    code = patch(main.read_text())
    for filename in HEADERS:
        copyfile(HERE / filename,source / filename)
    main.write_text(code)


if __name__=="__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("source",type=Path)
    apply(parser.parse_args().source)
