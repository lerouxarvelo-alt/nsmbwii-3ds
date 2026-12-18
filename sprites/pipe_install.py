"""Install moving pipes into an isolated campaign source and overlay."""
from argparse import ArgumentParser
from pathlib import Path
from shutil import copyfile

if __package__:
    from . import pipe_assets
    from .rider_config import HERE, OUTPUT
else:
    import pipe_assets
    from rider_config import HERE, OUTPUT

HEADERS = ("WiiItem.hpp", "WiiPipe.hpp", "WiiPipeGame.hpp", "ObjPolDraw.hpp")
HOOKS = (0x003dda50, 0x003dd584)


def patch(text):
    include = '#include "WiiPipeGame.hpp"'
    dispatcher = '#include "ObjPolDraw.hpp"'
    enabled = '#ifndef TWIN_PIPES\n#define TWIN_PIPES 1\n#endif'
    if include in text:
        if dispatcher in text:
            return text
        return text.replace(include, enabled + '\n' + include + '\n' + dispatcher, 1)
    hooks = (
        ('#include "WiiTerrain.hpp"', '#include "WiiTerrain.hpp"\n' + enabled + '\n' + include + '\n' + dispatcher),
        ('nativeBud.clear();', 'wii_pipe::clear();\n    nativeBud.clear();'),
        ('ResourceMgr::loadCourseMergedModelResources();',
         'wii_pipe::fetch(resources);\n    ResourceMgr::loadCourseMergedModelResources();'),
        ('if(draw) { draw->~SimpleRenderer();',
         'wii_pipe::unload(ResourceMgr::instance);\n    if(draw) { draw->~SimpleRenderer();'),
    )
    for before, after in hooks:
        if text.count(before) != 1:
            raise ValueError("Expected one moving-pipe integration point at " + repr(before))
        text = text.replace(before, after)
    return text


def apply(source, romfs, generated=OUTPUT):
    source, generated = Path(source), Path(generated)
    main = source / "NSMB2.cpp"
    code = patch(main.read_text())
    pipe_assets.install(romfs, generated)
    for filename in HEADERS:
        copyfile(HERE / filename, source / filename)
    copyfile(generated / "WiiPipeData.hpp", source / "WiiPipeData.hpp")
    main.write_text(code)


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("romfs", type=Path)
    parser.add_argument("--generated", type=Path, default=OUTPUT)
    args = parser.parse_args()
    apply(args.source, args.romfs, args.generated)
