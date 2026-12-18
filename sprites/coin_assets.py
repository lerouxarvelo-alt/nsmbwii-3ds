"""Read coin links and dance poses from the owner's unmodified Wii data."""
from collections import Counter, defaultdict
from hashlib import sha256
from pathlib import Path
from struct import unpack_from

if __package__:
    from .rider_assets import OBJECT, OUTPUT, clips, save
else:
    from rider_assets import OBJECT, OUTPUT, clips, save
import wii

DANCE_HASH = "bcd7faed6261c7ff987887707a87f2de3a94b9f3b2c2890b7136f746dd56baf0"
TYPES = (147, 172, 212, 237, 371, 382, 459, 461, 474)


def source_rooms():
    """The four bespoke coin modes occur in regular levels or their side rooms."""
    for path in wii.levels():
        world, stage = map(int, path.stem.split("-"))
        if world not in range(1, 10) or not (1 <= stage <= 8 or stage in (21, 22, 24, 38)):
            continue
        files = wii.load_wii(path)
        for area in wii.areas(files):
            data = wii.blocks(files["course/course%d.bin" % area])[7]
            zones = defaultdict(list)
            for raw in wii.rows(data, 16, b"\xff"*4):
                t, x, y, settings, zone, layer = unpack_from(">3H2xIBB", raw)
                if t not in TYPES or (t == 147 and (settings >> 20 & 15) not in (4,6,7,8)):
                    continue
                zones[zone].append((t,x,y,settings,layer))
            for z, entries in sorted(zones.items()):
                yield (world << 8 | stage, area-1, z), entries


def dance():
    raw = (OBJECT / "BGM_anim_dummy.arc").read_bytes()
    if sha256(raw).hexdigest() != DANCE_HASH:
        raise ValueError("Unexpected Wii Object/BGM_anim_dummy.arc")
    anim = clips(wii.load_wii(raw)["g3d/BGM_anim_dummy.brres"])
    for key in ("BGM_anim_LtoR", "BGM_anim_RtoL"):
        clip = anim[key]
        if clip.end != 60 or clip.loop:
            raise ValueError("Unexpected dancing actor duration")
        # Quarter-frame samples keep linear interpolation errors below 0.01 px.
        for j in range(241):
            joint = clip.at("BGM_anim_dummy_model", j / 4.)
            yield tuple(round(v*512) for v in joint[6:8])


def tables():
    rooms, sites, hills, rings, blue, bolts = [], [], [], [], [], []
    for room, source in source_rooms():
        start = len(sites)
        first_hill = len(hills)
        first_ring = len(rings)
        first_blue = len(blue)
        first_bolt = len(bolts)
        parents = {}
        controllers = []
        tempo = 0
        for t,x,y,d,layer in source:
            if t == 212:
                if d >> 24:
                    if d>>24 in parents:
                        raise ValueError("Duplicate hill link")
                    parents[d>>24] = len(hills)
                hills.append((x+8,y,d,layer))
            elif t == 147:
                sites.append((x+8,y+8,d>>20 & 15,d>>24))
            elif t in (459,461):
                controllers.append(d)
            elif t == 474:
                # All nine orchestral controllers in these areas use the same
                # 113 BPM. Wii samples the channel every 3600/BPM updates.
                tempo = 113
            elif t in (172,382):
                bolts.append((x+8,y+8,d,t==172))
        for t,x,y,d,layer in source:
            if t == 371:
                rings.append((parents[d&255],d>>16 & 15,d>>8 & 255))
            if t == 237 and any(d&15 == ctrl&15 for ctrl in controllers):
                blue.append(((x+8)//16, (y+8)//16))
        if len(controllers) > 1:
            raise ValueError("Unexpected overlapping applause groups")
        ctrl = controllers[0] if controllers else 0
        quota = ctrl>>8 & 255
        if (ctrl>>16 & 255) != len(blue)-first_blue:
            raise ValueError("P-switch group count mismatch in %r" % (room,))
        if quota != sum(mode==8 and owner==ctrl&15 for x,y,mode,owner in sites[start:]):
            raise ValueError("Coin group count mismatch in %r" % (room,))
        if not tempo and any(mode in (4,7) for x,y,mode,owner in sites[start:]):
            raise ValueError("Dancing coin outside a music controller zone")
        room_data = (start, len(sites)-start, first_hill, len(hills)-first_hill,
                     first_ring, len(rings)-first_ring, first_blue, len(blue)-first_blue,
                     first_bolt, len(bolts)-first_bolt, tempo, quota)
        if any(room_data[1:10:2]):
            rooms.append(room+room_data)
    if Counter(p[2] for p in sites) != {4:136, 6:17, 7:118, 8:163}:
        raise ValueError("Unexpected Wii actor coin counts")
    if (len(rings), len(hills), len(bolts)) != (176, 94, 4):
        raise ValueError("Unexpected Wii rolling terrain or bolt count")
    return rooms,sites,hills,rings,blue,bolts


def generate(output=OUTPUT):
    output = Path(output)
    output.mkdir(exist_ok=True,parents=True)
    lines = ["#pragma once", "namespace wii_coins {"]
    rooms,sites,hills,rings,blue,bolts = tables()
    for name, group in (("Room rooms",rooms), ("Coin sites",sites),
                        ("Hill hills",hills), ("Ring rings",rings),
                        ("Blue blue",blue), ("Bolt bolts",bolts), ("Offset steps",dance())):
        lines.append("static constexpr "+name+"[]={")
        for row in group:
            lines.append("    {"+",".join(str(int(v)) for v in row)+"},")
        lines.append("};")
    lines.append("} // namespace wii_coins\n")
    save(output / "WiiCoinData.hpp", "\n".join(lines))


if __name__ == "__main__":
    generate()
