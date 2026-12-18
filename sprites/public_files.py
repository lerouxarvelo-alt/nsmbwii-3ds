"""Explicit source-only allowlist. No recursive globs, generated headers or game data."""
from pathlib import Path
from shutil import copyfile

HERE = Path(__file__).resolve().parent
FILES = (
    "README.md", "public_files.py", "sprites.py", "spines.py", "rail_blocks.py", "audit.py", "terrain.py",
    "WiiTerrain.hpp", "terrain_host.cpp", "DummyCampaign.hpp", "test-terrain.sh",
    "WiiCube.hpp", "WiiCubeGame.hpp", "cube_install.py", "cube_test.cpp",
    "WiiGeyser.hpp", "WiiGeyserGame.hpp", "geyser_assets.py", "geyser_install.py", "geyser_test.cpp",
    "WiiStorm.hpp", "WiiStormGame.hpp", "storm_assets.py", "storm_install.py", "storm_test.cpp",
    "WiiBubble.hpp", "WiiBubbleGame.hpp", "bubble_assets.py", "bubble_install.py", "bubble_test.cpp",
    "WiiFlying.hpp", "WiiFlyingGame.hpp", "flying_assets.py", "flying_install.py", "flying_test.cpp",
    "WiiThaw.hpp", "WiiThawGame.hpp", "thaw_assets.py", "thaw_install.py", "thaw_test.cpp",
    "WiiPipe.hpp", "WiiPipeGame.hpp", "pipe_assets.py", "pipe_install.py", "pipe_test.cpp",
    "WiiBlasterGame.hpp", "blaster_install.py",
    "WiiLavaJet.hpp", "WiiLavaJetGame.hpp", "lava_assets.py", "lava_install.py", "lava_test.cpp",
    "WiiRemote.hpp", "WiiRemoteGame.hpp", "remote_install.py", "remote_test.cpp",
    "WiiRailBlocks.hpp", "rail_install.py",
    "ambient_audio.py",
    "check.py", "rider_config.py", "rider_assets.py", "rider_audio.py",
    "rider_install.py", "rider_preview.py", "rider_fixture.hpp", "rider_core_test.cpp",
    "rider_pose_test.cpp", "WiiRider.hpp", "WiiRiderGame.hpp", "WiiRiderPose.hpp",
    "WiiItem.hpp", "WiiRiderModel.hpp", "WiiFruit.hpp", "WiiFruitGame.hpp", "fruit_assets.py",
)


def copy_to(folder):
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    for name in FILES:
        copyfile(HERE / name, folder / name)
    (folder / "test-terrain.sh").chmod(0o755)


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    copy_to(parser.parse_args().folder)
