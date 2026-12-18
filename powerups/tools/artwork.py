"""Render the small texture atlas and HUD away from the checkout."""
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def render(stage, inventory=None):
    node = shutil.which("node")
    if node is None:
        raise SystemExit("Node.js is required. See docs/BUILDING.md.")
    ui = stage / "ui"
    ui.mkdir(parents=True)
    (stage / "src").mkdir()
    scripts = ROOT / "ui"

    def run(script, *args):
        subprocess.run([node, scripts / script, *args], cwd=ui, check=True)

    run("atlas.cjs")
    if inventory is not None:
        run("inventory.cjs", inventory.resolve())
        run("make.cjs")
    return ui
