"""Frame the elevated W1 Coin Hunt route in both fresh and prepared builds."""
from pathlib import Path
from struct import pack_into, unpack_from
import sys
import gold


def reveal(path):
    # This operates on the filtered overlay, never the user's inputs or cache.
    if path.name != 'W01-20.sarc':
        raise ValueError('Expected the World 1 Coin Hunt overlay')
    files = gold.load_gold(path)
    for area, bottom in ((1, 536), (2, 545)):
        name = f'course/course{area}.bin'
        parts = gold.blocks(files[name])
        zone = bytearray(parts[9])
        top, _, height = unpack_from('<3H', zone, 2)
        if len(zone) != 28 or top + height != bottom:
            raise ValueError(f'Unexpected W1 Coin Hunt bounds in room {area}')
        # The Wii descriptor begins below the upper bricks. Leave every
        # floor, actor, pipe and room boundary in place as the camera rises.
        if top > 144:
            pack_into('<H',zone,2,144)
            pack_into('<H',zone,6,bottom-144)
            parts[9] = bytes(zone)
            files[name] = gold.rebuild(parts)
    path.write_bytes(gold.sarc(files))


if __name__ == '__main__':
    reveal(Path(sys.argv[1]))
