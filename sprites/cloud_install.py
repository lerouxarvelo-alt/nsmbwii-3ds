"""Install the 4-5 cloud blocks in an assembled modular Gold source tree."""
from pathlib import Path
from shutil import copyfile

if __package__:
    from .rider_config import OUTPUT
else:
    from rider_config import OUTPUT

HERE = Path(__file__).resolve().parent
HEADERS = ("WiiItem.hpp", "WiiCloud.hpp", "WiiCloudGame.hpp")
ITEMS = ("WiiCloudBlock.bcres", "WiiCloudEyes.bcres")
# The two ARM calls are the native Spiny selector and Lakitu hand update.
HOOKS = (0x0043DAFC, 0x0043F478)
POINTS = (
    ("Environment.hpp", '#include "WiiTerrain.hpp"', '#include "WiiCloudGame.hpp"', True),
    ("MapRig.hpp", "    ResourceMgr::loadCourseMergedModelResources();",
     "    wii_cloud::fetch(resources);", False),
    ("PlayerUpdate.hpp", "    auto now=contact(p);", "    wii_cloud::tick(p);", True),
    ("Effects.hpp", "void iceDraw() {", "    wii_cloud::draw(session, game.z);", True),
    ("Lifecycle.hpp", "    nativeBud.clear();", "    wii_cloud::clear();", False),
    ("ActorHooks.hpp", "    if(draw) { draw->~SimpleRenderer(); painter.clear(); draw=nullptr; }",
     "    wii_cloud::unload(ResourceMgr::instance);", False),
    ("Physics.hpp", "    bool surface=false;",
     "    if(wii_cloud::riding(p))blocked=true;", False),
)


def patch(source):
    """Add guarded callbacks once. Validate every anchor before editing files."""
    edits = []
    for filename, before, line, after in POINTS:
        path = Path(source) / filename
        text = path.read_text()
        if line in text:
            continue
        if text.count(before) != 1:
            raise ValueError(f"Expected one {filename} anchor for {line.strip()}")
        code = "#if TWIN_CLOUD_BLOCKS\n" + line + "\n#endif"
        pair = (before, code) if after else (code, before)
        replace = "\n".join(pair)
        edits.append((path, text.replace(before, replace)))
    for path, text in edits:
        path.write_text(text)


def apply(source, romfs, generated=OUTPUT):
    source, generated = Path(source), Path(generated)
    for name in HEADERS:
        copyfile(HERE / name, source / name)
    copyfile(generated / "WiiCloudData.hpp", source / "WiiCloudData.hpp")
    items = Path(romfs) / "Model/Item"
    items.mkdir(parents=True, exist_ok=True)
    for name in ITEMS:
        copyfile(generated / name, items / name)
    patch(source)
