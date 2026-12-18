"""Enable Wii 7-2 native water balls in a disposable campaign build."""
from argparse import ArgumentParser
from pathlib import Path
from shutil import copyfile

if __package__:
    from .rider_config import HERE, OUTPUT
else:
    from rider_config import HERE, OUTPUT


def patch(text):
    if '#include "WiiBubbleGame.hpp"' in text:
        return text
    hooks = (
        ('    const bool propel=form==outfit::Propeller && !blocked;',
         '    float localLevel;\n    if(!surface && wet)surface=wii_bubbles::atSurface(p->position,localLevel);\n    const bool propel=form==outfit::Propeller && !blocked;'),
        ("""    if(moves.onWater && TileMgr::instance) {
        p->speed.y=clamp((TileMgr::instance->liquidLevel-1.f-p->position.y)*.55f,-1.5f,1.6f)+clamp(-p->accelerationY,0,.34f);
    }""",
         """    float slideY;
    if(moves.onWater && wii_bubbles::slideLevel(p->position,slideY)) {
        p->speed.y=clamp((slideY-1.f-p->position.y)*.55f,-1.5f,1.6f)+clamp(-p->accelerationY,0,.34f);
    }"""),
        ('ResourceMgr::loadCourseMergedModelResources();',
         'ResourceMgr::loadCourseMergedModelResources();\n    wii_bubbles::fetch(resources);'),
        ('#include "WiiTerrain.hpp"', '#include "WiiBubbleGame.hpp"\n#include "WiiTerrain.hpp"'),
        ('wii_terrain::apply(p,now);', 'wii_terrain::apply(p,now);\n    wii_bubbles::tick();'),
        ('void iceDraw() {', 'void iceDraw() {\n    wii_bubbles::scene.draw(session && !scripted,game.z);'),
        ('void iceCourseExit() {', 'void iceCourseExit() {\n    wii_bubbles::scene.clear();\n    wii_bubbles::unload(ResourceMgr::instance);'),
        ('nativeBud.clear();', 'nativeBud.clear();\n    wii_bubbles::reset();'),
        ('bool water(const Box&,float& y) const {',
         'bool water(const Box& object,float& y) const {\n'
         '        if(wii_bubbles::query(object.x,object.y,&y))return true;'),
    )
    for before, after in hooks:
        if text.count(before) != 1:
            raise ValueError("Expected one water-ball hook at " + repr(before))
        text = text.replace(before, after)
    return text


def apply(source, generated=OUTPUT):
    source = Path(source)
    main = source / "NSMB2.cpp"
    code = patch(main.read_text())
    for name in ("WiiBubble.hpp", "WiiBubbleGame.hpp"):
        copyfile(HERE / name, source / name)
    copyfile(Path(generated) / "WiiBubbleData.hpp", source / "WiiBubbleData.hpp")
    main.write_text(code)


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--generated", type=Path, default=OUTPUT)
    args = parser.parse_args()
    apply(args.source, args.generated)
