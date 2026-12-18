"""Install the optional mount feature into a disposable campaign build tree.

Call apply(source, romfs) after the campaign, reward and terrain hooks are
present. Inputs are build copies. Never pass an original RomFS or checkout.
"""
import argparse
from pathlib import Path
from shutil import copyfile

if __package__:
    from .rider_config import HERE, OUTPUT as GENERATED
else:
    from rider_config import HERE, OUTPUT as GENERATED
HEADERS = ("WiiRider.hpp", "WiiRiderPose.hpp", "WiiItem.hpp", "WiiRiderModel.hpp", "WiiRiderGame.hpp",
           "WiiFruit.hpp", "WiiFruitGame.hpp")


def replace_once(text, needle, replacement):
    """Make repeated installation harmless and fail closed on upstream drift."""
    if text.count(replacement) == 1:
        return text
    if text.count(needle) != 1:
        raise ValueError("Expected one mount hook at " + repr(needle))
    return text.replace(needle, replacement)


def patch_main(text):
    text = replace_once(text, '#include "Rewards.hpp"',
                        '#include "WiiRiderGame.hpp"\n#include "Rewards.hpp"')
    appends = (
        ('if(session || draw)dynamicgfx::finishDraws();', 'riding::clear();'),
        ('for(int i=0;i<2;++i)prize::Item::fetch(resources,i);', 'riding::Model::fetch(resources);'),
        ('for(int i=0;i<2;++i)prize::Item::unload(ResourceMgr::instance,i);', 'riding::Model::unload(ResourceMgr::instance);'),
        ('channel.tick();', 'if(riding::controlsFor(keys))return;'),
        ('static void footstep(PlayerObject* p,int id) {', 'if(riding::stepAudio(p,id))return;'),
        ('wardrobe.fit(*activeRig,*body);', '''    if(riding::goal.hopping()) {
            riding::goal.hop(*activeRig,*body);
            playback.blend.clear();
            return;
        }
        if((!scripted || riding::presenting()) && riding::mount.mounted()) {
            riding::mount.pose.applyRider(*activeRig,*body);
            playback.blend.clear();
            return;
        }'''),
        ('if(scripted) {\n        if(!session)return;', '    riding::transition(p);'),
        ('wardrobe.commitRotor();', '    riding::model.commit();'),
        ('const int previous=frostpose::drawing;', '''const bool wasCargo=riding::drawCargo;
    riding::drawCargo=session && riding::cargo(a);
    if(session && (!scripted || riding::presenting()) && a && a->getId().getValue()==owner && Renderer::instance()
       && (riding::presenting() || ice::absval(riding::mount.x-marker.x)<300))
        riding::model.draw(riding::mount,game.z);'''),
        ('frostpose::drawing=previous;', 'riding::drawCargo=wasCargo;'),
        ('if(session) frostpose::relocate(sim,wrapper,game.z);', 'if(session)riding::relocate(wrapper);'),
    )
    for anchor, addition in appends:
        text = replace_once(text, anchor, anchor + '\n    ' + addition)
    text = replace_once(text, 'if(scripted || !moves.freeShot())return false;',
                        'if(scripted || riding::mount.mounted() || !moves.freeShot())return false;')
    text = replace_once(text, 'moves.update(now);', '''riding::tick(p,in,now);
    if(riding::mount.mounted())moves.reset(form);
    else moves.update(now);''')
    text = replace_once(text, 'if(moves.flying() && p->scrollMode==0)',
                        'const bool needsLiftView=moves.flying() || riding::mount.mounted();\n'
                        '    if(needsLiftView && p->scrollMode==0)')
    text = replace_once(text, 'if(!moves.flying() && flightView)', 'if(!needsLiftView && flightView)')
    text = replace_once(text, 'riding::Model::fetch(resources);',
                        'riding::Model::fetch(resources);\n    riding::Orchard::fetch(resources);')
    text = replace_once(text, 'riding::Model::unload(ResourceMgr::instance);',
                        'riding::Model::unload(ResourceMgr::instance);\n    riding::Orchard::unload(ResourceMgr::instance);')
    text = replace_once(text, 'riding::model.draw(riding::mount,game.z);',
                        'riding::model.draw(riding::mount,game.z,riding::goal,activeRig);\n'
                        '    if(session && !scripted && a && a->getId().getValue()==owner && Renderer::instance())\n'
                        '        riding::orchard.draw(campaign::levelKey(),riding::mount,marker.x,game.z);')
    return replace_once(text, 'if(wardrobe.spinQueued || prize::spinning) {',
                        'if(wardrobe.spinQueued || prize::spinning || riding::model.pending) {')


def patch_reward(text):
    needle = 'auto* item=mgr->createItem(pos,sprite,type);'
    return replace_once(text, needle, 'if(riding::egg(pos,type))return nullptr;\n    ' + needle)


def apply(source, romfs=None, generated=GENERATED):
    source, generated = Path(source), Path(generated)
    main, reward = source / "NSMB2.cpp", source / "Rewards.hpp"
    code = patch_main(main.read_text())
    reward_code = patch_reward(reward.read_text())
    for filename in HEADERS:
        copyfile(HERE / filename, source / filename)
    for filename in ("WiiRiderData.hpp", "WiiRiderSounds.hpp", "WiiFruitData.hpp"):
        copyfile(generated / filename, source / filename)
    if romfs:
        item_dir = Path(romfs) / "Model" / "Item"
        item_dir.mkdir(exist_ok=True, parents=True)
        for filename in ("WiiYoshi.bcres", "WiiBerry.bcres", "WiiPrize.bcres"):
            copyfile(generated / filename, item_dir / filename)
        sound_dir = Path(romfs) / "Sound"
        sound_dir.mkdir(exist_ok=True, parents=True)
        copyfile(generated / "BigRedSound.bcsar", sound_dir / "BigRedSound.bcsar")
    main.write_text(code)
    reward.write_text(reward_code)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("romfs", type=Path)
    parser.add_argument("--generated", type=Path, default=GENERATED)
    args = parser.parse_args()
    apply(args.source, args.romfs, args.generated)
