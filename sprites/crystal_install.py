"""Install the independent crystal pivots in a generated Gold source tree."""
from pathlib import Path
from shutil import copyfile

if __package__:
    from .rider_config import OUTPUT
else:
    from rider_config import OUTPUT

HERE = Path(__file__).resolve().parent
POINTS = (
    ("Runtime.hpp", '#include "WiiCrystalGame.hpp"'),
    ("MapRig.hpp", "    wii_crystals::fetch(resources);"),
    ("Effects.hpp", "    wii_crystals::draw();"),
    ("ActorHooks.hpp", "    wii_crystals::unload(ResourceMgr::instance);"),
    ("Lifecycle.hpp", "    wii_crystals::clear();"),
    ("PlayerUpdate.hpp", "    wii_crystals::tick(p);"),
)


def patch(source, *, modules=None):
    edits = {}
    for name, line in POINTS:
        path = (modules / "frost" if modules and name=="Effects.hpp" else Path(source)) / name
        text = path.read_text()
        if line in text:
            continue
        anchor = "#if TWIN_PIPE_HILLS"
        if text.count(anchor) != 1:
            raise ValueError(f"Expected one installation point in {name} for {line}")
        code = "#if TWIN_CRYSTALS\n" + line + "\n#endif\n"
        edits[path] = text.replace(anchor, code + anchor)
    path = Path(source) / "Runtime.hpp"
    text = edits.get(path, path.read_text())
    if "wii_crystals::sample" not in text:
        entry = "namespace {\nusing namespace ice;"
        declarations = """#if TWIN_CRYSTALS
namespace wii_crystals {
static ice::Tile sample(float x,float y);
template<class World> static int support(World&,ice::Block&,float);
}
#endif
#if TWIN_ROTORS
namespace wii_rotor {
static int shotContact(unsigned,ice::Shot&,const ice::Player&);
template<class World> static int support(World&,ice::Block&,float);
}
#endif
"""
        rail = """#if TWIN_RAIL_CARGO
    int support(Block& b,float drop) {return wii_cargo::support(*this,b,drop);}
#endif"""
        contacts = """#if TWIN_ROTORS
    int shotContact(Shot& s,const Player& p) const {
        return wii_rotor::shotContact(layer,s,p);
    }
#endif
#if TWIN_CRYSTALS || TWIN_RAIL_CARGO || TWIN_ROTORS
    int support(Block& b,float drop) {
        int result=0;
#if TWIN_CRYSTALS
        result=wii_crystals::support(*this,b,drop);
#endif
#if TWIN_ROTORS
        if(!result)result=wii_rotor::support(*this,b,drop);
#endif
#if TWIN_RAIL_CARGO
        if(!result)result=wii_cargo::support(*this,b,drop);
#endif
        return result;
    }
#endif"""
        tiles = "    Tile tile(float x,float y) const {"
        extra = """
#if TWIN_CRYSTALS
        if(!layer) {
            auto material=wii_crystals::sample(x,y);
            if(material!=Tile::Air)return material;
        }
#endif"""
        if any(text.count(anchor)!=1 for anchor in (entry,rail,tiles)):
            raise ValueError("Expected ice physics adapter in Runtime.hpp")
        text = text.replace(entry, declarations+entry).replace(rail, contacts)
        edits[path] = text.replace(tiles, tiles+extra)
    path = (modules / "blocks" if modules else Path(source)) / "Rewards.hpp"
    if path.is_file():
        text = path.read_text()
        anchor = "static outfit::Form find(unsigned key,unsigned area,const Vec3f& pos) {"
        if 'const Vec3f& pos,bool roulette=false)' in text:
            anchor = anchor.replace("pos)", "pos,bool roulette=false)")
        line = "    if(wii_crystals::iceReward(key,area,pos))return outfit::Ice;"
        if line not in text:
            if text.count(anchor) != 1:
                raise ValueError("Expected one block reward resolver")
            code = "\n#if TWIN_CRYSTALS && TWIN_ICE\n" + line + "\n#endif"
            edits[path] = text.replace(anchor, anchor + code)
    for path, text in edits.items():
        path.write_text(text)


def apply(source, romfs, generated=OUTPUT):
    source = Path(source)
    for name in ("WiiCrystal.hpp", "WiiCrystalGame.hpp"):
        copyfile(HERE / name, source / name)
    name = "WiiCrystalData.hpp"
    copyfile(Path(generated) / name, source / name)
    items = Path(romfs) / "Model/Item"
    items.mkdir(parents=True, exist_ok=True)
    if __package__:
        from .crystal_assets import KEYS
    else:
        from crystal_assets import KEYS
    for key in KEYS:
        name = key + ".bcres"
        copyfile(Path(generated) / name, items / name)
    patch(source)


def pow_coins(source, *, sprites=None):
    """Optional after both crystal and blue POW modules have been installed."""
    source = Path(source)
    if sprites is None:
        for name in ("WiiCrystalCoin.hpp", "WiiCrystalPow.hpp"):
            copyfile(HERE / name, source / name)
    edits = {}
    for name, anchor, line, after in (
        ("WiiPowGame.hpp", "namespace wii_pow {",
         "namespace wii_crystal_pow { static void clear(); static void burst(); }", False),
        ("WiiPowGame.hpp", "    impact={};active=false;",
         "    wii_crystal_pow::clear();", False),
        ("WiiPowGame.hpp", "    impact.start(b);",
         "    wii_crystal_pow::burst();", True),
        ("Runtime.hpp", '#include "WiiCrystalGame.hpp"',
         '#include "WiiCrystalPow.hpp"', True),
    ):
        path = (sprites if sprites and name=="WiiPowGame.hpp" else source) / name
        text = edits.get(path, path.read_text())
        if line in text:
            continue
        if text.count(anchor) != 1:
            raise ValueError(f"Expected one installation point in {name} for {line}")
        code = "#if TWIN_CRYSTAL_POW\n" + line + "\n#endif"
        edits[path] = text.replace(anchor, "\n".join((anchor,code) if after else (code,anchor)))
    for path, text in edits.items():
        path.write_text(text)
