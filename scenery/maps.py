"""Open BRRES resources and the route graph in an extracted Wii WorldMap folder."""
import os
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent
SOURCE = Path(os.environ.get('NSMBW_WORLD_MAP', ROOT.parent / 'private' / 'WorldMap'))
POWERUPS = Path(os.environ.get('NSMB2_POWERUPS', ROOT.parent / 'powerups'))
sys.path[:0] = [str(ROOT.parent / 'course'), str(POWERUPS / 'tools')]
import wii
try:
    import wii_mesh as mesh
except ImportError as error:
    raise ImportError('Set NSMB2_POWERUPS to the repository containing tools/wii_mesh.py') from error

from wii_mesh import u, s, H, get, group, brres, groups


def load(name):
    """Load a single archive. Decode all its geometry before loading another."""
    data = wii.load_wii(SOURCE / (name + '.arc'))['g3d/model.brres']
    mesh.load(data)
    return list(brres(data))


def routes():
    return wii.load_wii(SOURCE / 'RouteInfo.arc')
