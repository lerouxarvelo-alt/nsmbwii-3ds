"""Exercise the conversion, stage movement, rider, graphics and sound locally."""
import argparse
from pathlib import Path
import os
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.dont_write_bytecode = True
from rider_config import HERE, OUTPUT, POWERUPS, TOOLS, OBJECT
sys.path.insert(0, str(TOOLS))


def compile_test(task, work, args=()):
    """Copy tests to scratch to isolate generated includes from prior builds."""
    path = work / (task + ".cpp")
    shutil.copyfile(HERE / path.name, path)
    exe = work / task
    command = [os.environ.get("CXX", "c++"), "-std=c++17", "-O2",
                    "-Wall", "-Werror", "-Wno-missing-braces", "-iquote", str(work), "-iquote", str(POWERUPS / "src"),
                    "-iquote", str(OUTPUT), str(path), "-o", str(exe)]
    result = subprocess.run(command, stderr=subprocess.PIPE)
    if result.returncode and sys.platform == "darwin" and b"tapi error" in result.stderr:
        # Apple's command-line Python can select a newer SDK than
        # the linker accepts. Fall back to the stable SDK symlink.
        stable = Path(os.getenv("SDKROOT", "")).parent / "MacOSX.sdk"
        if stable.is_dir():
            os.environ["SDKROOT"] = str(stable.resolve())
            result = subprocess.run(command, stderr=subprocess.PIPE)
    if result.returncode:
        sys.stderr.buffer.write(result.stderr)
        result.check_returncode()
    subprocess.run([str(exe), *map(str, args)], check=True, cwd=work)


def movement(work):
    import terrain
    for file in ("DummyCampaign.hpp", "WiiTerrain.hpp"):
        shutil.copyfile(HERE / file, work / file)
    terrain.generate(work / "WiiSlopes.hpp")
    compile_test("terrain_host", work)
    for feature in ("Cube", "Geyser", "Storm", "Bubble", "Flying"):
        name = f"Wii{feature}.hpp"
        shutil.copyfile(HERE / name, work / name)
        compile_test(feature.lower() + "_test", work)


def extra_audio(work):
    """Both event numberings must preserve the power-up and mount prefixes."""
    import ambient_audio
    import rider_audio
    compiler = rider_audio.compiler_copy()
    original = (OUTPUT / "BigRedSound.bcsar").read_bytes()
    prefix = rider_audio.sound_rows(compiler, original)
    for mount in (False, True):
        output = work / ("audio-all" if mount else "audio-no-mount")
        ambient_audio.build(mount=mount, output=output)
        data = (output / "BigRedSound.bcsar").read_bytes()
        rows = rider_audio.sound_rows(compiler, data)
        count = len(prefix) if mount else rider_audio.FIRST_NEW & 0xFFFFFF
        assert len(rows) == count + len(ambient_audio.EVENTS)
        for before, after in zip(prefix[:count], rows):
            assert original[before:before + 100] == data[after:after + 100]
        if mount:
            assert ((output / "WiiRiderSounds.hpp").read_bytes() ==
                    (OUTPUT / "WiiRiderSounds.hpp").read_bytes())
        header = (output / "WiiAmbientSounds.hpp").read_text()
        for offset, event in enumerate(ambient_audio.EVENTS):
            assert f"{event.name}=0x{0x1000000 + count + offset:08X}" in header
        ambient_audio.install(work, work / "romfs", output)
        assert (work / "romfs/Sound/BigRedSound.bcsar").read_bytes() == data


def tracks(work):
    """Build the unmodified base pose include in scratch for the C++ tests."""
    import motion
    import wii_inputs
    archive = (OBJECT / "P_rcha.arc").read_bytes()
    source = wii_inputs.unpack(archive)["g3d/model.brres"]
    offsets = {name: pos for _, name, pos in wii_inputs.brres(source)
               if source[pos:pos + 4] == b"CHR0"}
    for group, clips in (("Ice-block selection", motion.ACTIONS),
                         ("Suits", motion.SUITS), ("Transitions", motion.TRANSITIONS)):
        folder = work / "Animations" / group
        folder.mkdir(parents=True)
        for name in clips:
            (folder / (name + ".chr0")).write_bytes(wii_inputs.standalone(source, offsets[name]))
    motion.write(work / "WiiTracks.hpp", work)


def rider(work, preview):
    import rider_assets
    import rider_audio
    import rider_install
    import cube_install
    import geyser_assets
    import geyser_install
    import storm_assets
    import storm_install
    import bubble_assets
    import bubble_install
    import flying_assets
    import flying_install
    rider_assets.generate()
    rider_audio.build()
    geyser_assets.generate()
    storm_assets.generate()
    bubble_assets.generate()
    flying_assets.generate()
    for file in ("WiiRider.hpp", "WiiRiderPose.hpp", "WiiFruit.hpp", "rider_fixture.hpp"):
        shutil.copyfile(HERE / file, work / file)
    tracks(work)
    compile_test("rider_core_test", work)
    compile_test("rider_pose_test", work, [OUTPUT / "framebuffer.bin"])
    if preview:
        import rider_preview
        rider_preview.preview()
        print("Preview written to", OUTPUT / "preview.png")
    game = (POWERUPS / "src/NSMB2.cpp").read_text()
    before = "static void stash(Powerup"
    game = game.replace(before, '#include "Rewards.hpp"\n' + before)
    game = '#include "WiiTerrain.hpp"\n' + game
    game = game.replace('auto now=contact(p);', 'auto now=contact(p);\n    wii_terrain::apply(p,now);')
    rewards = (HERE.parent / "tiles/Rewards.hpp").read_text()
    (work / "NSMB2.cpp").write_text(game)
    (work / "Rewards.hpp").write_text(rewards)
    def apply():
        rider_install.apply(work, work / "romfs")
        cube_install.apply(work)
        geyser_install.apply(work, work / "romfs")
        storm_install.apply(work)
        bubble_install.apply(work)
        flying_install.apply(work, work / "romfs")
    apply()
    patch = (work / "NSMB2.cpp").read_text()
    apply()
    assert patch == (work / "NSMB2.cpp").read_text()
    assert (work / "Rewards.hpp").read_text().count("riding::egg(") == 1
    assert patch.count("riding::tick(") == 1
    assert patch.count("wii_bubbles::tick(") == 1
    assert patch.count("wii_flying::tick(") == 1
    assert patch.count("wii_geyser::apply(") == patch.count("wii_storm::tick(") == 1
    for name in ("WiiYoshi.bcres", "WiiBerry.bcres", "WiiPrize.bcres", "WiiSand.bcres",
                 "WiiWing.bcres", "WiiHeavy.bcres", "WiiRay.bcres"):
        assert (work / "romfs/Model/Item" / name).read_bytes() == (OUTPUT / name).read_bytes()
    assert (work / "romfs/Sound/BigRedSound.bcsar").read_bytes() == (OUTPUT / "BigRedSound.bcsar").read_bytes()
    extra_audio(work)
    print("Installer is idempotent and all generated assets match.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--terrain-only", action="store_true")
    parser.add_argument("--preview", action="store_true",
                        help="Also use the local Mario.arc to check rider alignment")
    options = parser.parse_args()
    OUTPUT.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=OUTPUT) as scratch:
        work = Path(scratch)
        movement(work)
        if not options.terrain_only:
            rider(work, options.preview)
