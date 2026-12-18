"""Install the native Wii t197 implementation in an assembled Gold project."""
from pathlib import Path
from shutil import copyfile

if __package__:
    from .rider_config import OUTPUT
else:
    from rider_config import OUTPUT

HERE = Path(__file__).resolve().parent
HEADERS = ("WiiItem.hpp", "WiiClamp.hpp", "WiiClampGame.hpp")
ITEMS = ("WiiClampLower.bcres", "WiiClampUpper.bcres", "WiiClampEye.bcres", "WiiClampTongue.bcres")
POINTS = (
    ("SuitHost.hpp", '#include "Runtime.hpp"', '#include "WiiClampGame.hpp"', True),
    ("MapRig.hpp", "    ResourceMgr::loadCourseMergedModelResources();",
     "    wii_clamp::fetch(resources);", False),
    ("PlayerUpdate.hpp", "    auto now=contact(p);",
     "    if(wii_clamp::tick(p, now.blocked))now.blocked=true;", True),
    ("Effects.hpp", "void iceDraw() {", "    wii_clamp::draw(session, game.z);", True),
    ("Lifecycle.hpp", "    nativeBud.clear();", "    wii_clamp::clear();", False),
    ("ActorHooks.hpp", "    if(draw) { draw->~SimpleRenderer(); painter.clear(); draw=nullptr; }",
     "    wii_clamp::unload(ResourceMgr::instance);", False),
)


def patch(source):
    edits = []
    for filename, before, line, after in POINTS:
        path = Path(source) / filename
        text = path.read_text()
        if line in text:
            continue
        if text.count(before) != 1:
            raise ValueError(f"Expected one {filename} anchor for {line.strip()}")
        code = "#if TWIN_CLAMPY\n" + line + "\n#endif"
        parts = (before, code) if after else (code, before)
        edits.append((path, text.replace(before, "\n".join(parts))))
    for path, text in edits:
        path.write_text(text)


def apply(source, romfs, generated=OUTPUT):
    source, generated = Path(source), Path(generated)
    for name in HEADERS:
        copyfile(HERE / name, source / name)
    copyfile(generated / "WiiClampData.hpp", source / "WiiClampData.hpp")
    items = Path(romfs) / "Model/Item"
    items.mkdir(parents=True, exist_ok=True)
    for name in ITEMS:
        copyfile(generated / name, items / name)
    patch(source)
