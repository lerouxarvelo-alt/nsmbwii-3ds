"""Bake the frozen actors in Wii 9-7 into unused cells of Gold's ice tileset.

The camera can see dozens at once. Each frozen object and exposed Muncher
uses one native tile. The attack loop is projected from the disc skeleton,
and the geometry and material masks are sampled before ETC1A4 compression.
"""
from functools import lru_cache
from hashlib import sha256
from pathlib import Path
from struct import pack, pack_into, unpack_from
import subprocess

if __package__:
    from .flying_assets import Skeleton
    from .rider_assets import OBJECT, clips, load_wii, transform, w
else:
    from flying_assets import Skeleton
    from rider_assets import OBJECT, clips, load_wii, transform, w

import gold
import tilepacks
import wii

SOURCE = {
    "pakkun_black": "3ae1a13dfd5f8bfa5b87165608fbe7a021451f5d578421072a086abf787a0caf",
    "block_ice": "cee9f7c9e0ec4b7e7d31c7abcb3963417a56361a4b758256fb70f0843b8d15a6",
    "coin": "55310e00c7d178efad3a44d9b48f7a376a548df7cf22155005fd4b8a29070712",
}
# Pa2_kori has 256 Wii cells. Its converted S1 archive has room for 441.
FIRST = 256
RAW_TILE = 1024 + FIRST
LOOP = 10
SIZE = 24


def source(name):
    content = (OBJECT / (name + ".arc")).read_bytes()
    if sha256(content).hexdigest() != SOURCE[name]:
        raise ValueError("Expected Wii USA revision 2 Object/" + name + ".arc")
    data = load_wii(content)["g3d/" + name + ".brres"]
    w.load(data)
    return data


def intensity(name):
    """Decode the tiled GX I8 / IA8 ice material masks."""
    p = w.idx[name]
    width, height, kind = w.get(p + 28, "HHI")
    if kind not in (1, 3):
        raise ValueError("Unexpected ice texture format")
    start = p + w.u(w.data, p + 16)
    bw = 4 if kind == 3 else 8

    def read(x, y):
        block = (y//4) * (width//bw) + x//bw
        index = (y%4) * bw + x%bw
        return w.data[start + block*32 + index*(8//bw)] / 255

    return [[read(x, y) for x in range(width)] for y in range(height)]


def coin():
    source("coin")
    tex = w.rgb5a3("coin_body")
    p = w.idx["coin_body"]
    start = p + w.u(w.data, p + 16)
    result = []
    for j in range(SIZE):
        row = []
        for i in range(SIZE):
            x, y = (i-3)*32//18, (j-2)*32//20
            value = None
            if 0 <= x < 32 and 0 <= y < 32:
                index = (y//4*8+x//4)*16+(y%4)*4+x%4
                if w.H(w.data, start+index*2) & 0xf000:
                    value = tex[y][x]
            row.append(value)
        result.append(row)
    return result


def channel(n):
    return max(0, min(255, round(n)))


def shell(pose, vertices, triangles, skin, light):
    """Side-on orthographic projection of a single MDL0 Muncher pose."""
    points = []
    for bone, position, normal, _, (s, t) in vertices:
        x, y, z = transform(pose[bone], position)
        nx, ny, nz = transform(pose[bone], normal, False)
        # View the two jaws in profile. The GX light map supplies highlights.
        u = max(0, min(31, round(15.5+15*nz)))
        v = max(0, min(31, round(15.5-15*ny)))
        r, g, b = skin[int(t*8)%8][int(s*8)%8]
        diffuse = max(.48, min(1, .72 + .3*ny - .15*nz - .13*nx))
        shine = 10 + 118 * light[v][u]
        rgb = tuple(channel(k*diffuse+shine) for k in (r, g, b))
        points.append((SIZE/2+1.42*z, SIZE-1.4*y, -x, rgb))
    output = [[None]*SIZE for _ in range(SIZE)]
    depth = [[-999.]*SIZE for _ in range(SIZE)]
    for a, b, c in triangles:
        ax, ay, az, ca = points[a]
        bx, by, bz, cb = points[b]
        cx, cy, cz, cc = points[c]
        area = (by-cy)*(ax-cx)+(cx-bx)*(ay-cy)
        if abs(area) < 1.e-6:
            continue
        for j in range(max(0, int(min(ay,by,cy))), min(SIZE, int(max(ay,by,cy))+1)):
            for i in range(max(0, int(min(ax,bx,cx))), min(SIZE, int(max(ax,bx,cx))+1)):
                x, y = i+.5-cx, j+.5-cy
                u = ((by-cy)*x+(cx-bx)*y)/area
                v = ((cy-ay)*x+(ax-cx)*y)/area
                q = 1-u-v
                if min(u,v,q) < -1.e-6:
                    continue
                z = az*u+bz*v+cz*q
                if z < depth[j][i]:
                    continue
                depth[j][i] = z
                output[j][i] = tuple(channel(aa*u+bb*v+dd*q) for aa,bb,dd in zip(ca,cb,cc))
    return output


def frames():
    data = source("pakkun_black")
    model = next(p for g,_,p in w.brres(data) if g.startswith("3DModels"))
    rig, clip = Skeleton(model), clips(data)["attack"]
    assert clip.end == LOOP
    vertices, triangles = w.vertices(model, 0)
    light = intensity("pakkun_black_env")
    active = w.cmpr("pakkun_black.0")
    cold = w.cmpr("pakkun_black.1")
    poses = [rig.sample(clip, n) for n in range(LOOP)]
    rest = shell(poses[7], vertices, triangles, cold, light)
    loop = [shell(pose, vertices, triangles, active, light) for pose in poses]
    return rest, loop


def frozen(image, inside, outside, glint):
    result = []
    for y, row in enumerate(image):
        line = []
        for x, pixel in enumerate(row):
            i, j = 64*x//SIZE, 64+64*y//SIZE
            edge = min(x, y, SIZE-1-x, SIZE-1-y)
            if edge == 0 and x in (0, SIZE-1) and y in (0, SIZE-1):
                line.append(None)
                continue
            if edge == 0:
                line.append((181,246,255) if y == 0 or x == 0 else (51,140,213))
                continue
            if edge == 1:
                line.append((243,255,255) if y == 1 or x == 1 else (145,230,255))
                continue
            facet = outside[j][i]*76 - inside[j][i]*42
            frost = (81+facet, 161+facet, 212+facet)
            if pixel is not None:
                frost = tuple(.8*src+.2*sky for src,sky in zip(pixel, frost))
            amount = glint[y*64//SIZE][(x*64//SIZE+21)%64] * (.14 if pixel else .24)
            line.append(tuple(channel(c+(255-c)*amount) for c in frost))
        result.append(line)
    return result


def images():
    solid, loop = frames()
    gold_coin = coin()
    source("block_ice")
    masks = tuple(intensity(n) for n in ("ice_inside", "ice_outside", "ice_HighLight"))
    return [frozen(solid, *masks), frozen(gold_coin, *masks)] + loop


@lru_cache(maxsize=1)
def art():
    raw = bytearray(524288)
    for cell, image in enumerate(images()):
        for y, row in enumerate(image):
            for x, rgb in enumerate(row):
                if rgb is None:
                    continue
                r, g, b = (min(31, (v+4)//8) for v in rgb)
                pixel = 0x8000 | (r<<10) | (g<<5) | b
                i, j = 32*cell+x+4, y+4
                offset = ((j//4*256+i//4)*16+(j%4)*4+i%4)*2
                pack_into(">H", raw, offset, pixel)
    return subprocess.run([str(tilepacks.baker())], input=raw, stdout=subprocess.PIPE,
                          check=True).stdout


def patch_unit(data, name):
    """Append two objects. Existing Gold-derived object indices stay stable."""
    files = gold.load_gold(data)
    base = "BG_unt/" + name
    obj = bytearray(files[base+".bin"])
    hd = bytearray(files[base+"_hd.bin"])
    chk = bytearray(files["BG_chk/d_bgchk_"+name+".bin"])
    c = files["BG_tex/"+name+".ctpk"]
    if len(c) != 262272 or len(chk) != 8*441:
        raise ValueError("Expected converted Pa2_kori")
    texture = bytearray(c[128:])
    count = len(tilepacks.load("Pa2_kori")["Pa2_kori_hd.bin"])//4
    extra = b"".join(pack("<BHBB", 0, RAW_TILE+n, 254, 255) for n in range(2))
    if len(hd) == count*6:
        for n in range(2):
            hd.extend(pack("<HBBH", len(obj)+5*n, 1, 1, 0))
        obj.extend(extra)
    elif not (len(hd) == (count+2)*6 and obj.endswith(extra)):
        raise ValueError("Conflicting additions to Pa2_kori object slots")
    source_art = art()
    for n in range(LOOP+2):
        index = FIRST+n
        tilepacks.copy_cell(texture, index, source_art, n)
        # Frozen surfaces are slippery. Once exposed the hazard acts
        # exactly like Gold's upward-facing spike (J_Kihon object 67).
        code = (0, 0x101) if n < 2 else (0x5000f, 1)
        pack_into("<II", chk, index*8, *code)
    files[base+".bin"] = bytes(obj)
    files[base+"_hd.bin"] = bytes(hd)
    files["BG_chk/d_bgchk_"+name+".bin"] = bytes(chk)
    files["BG_tex/"+name+".ctpk"] = c[:128]+texture
    return tilepacks.sarc(files), 0x2000+count


def placements():
    room = load_wii(wii.STAGE/"09-07.arc")["course/course1.bin"]
    mouths, coins = set(), set()
    for row in wii.rows(wii.blocks(room)[7], 16, b"\xff"*4):
        t, x, y, flags = unpack_from(">3H2xI", row)
        if t == 342 and flags&1:
            mouths.add((x//16, y//16))
        if t == 147 and flags&15 == 15:
            coins.add((x, y))
    if (len(mouths),len(coins)) != (147,132):
        raise ValueError("Unexpected frozen actor count in Wii 9-7")
    return mouths, coins


def patch_course(data, name, first_object):
    files = gold.load_gold(data)
    key = "course/course1"
    parts = gold.blocks(files[key+".bin"])
    if parts[0][64:96].split(b"\0")[0] != name.encode("ascii"):
        raise ValueError("Expected Stage 9-7's converted Pa2_kori in slot 2")
    mouths, coins = placements()
    frozen_coins = {(x//16,y//16) for x,y in coins}
    bg = files[key+"_bgdatL1.bin"]
    if len(frozen_coins) != len(coins) or frozen_coins & mouths:
        raise ValueError("Overlapping ice cells")
    # Retain a native coin when the block melts by writing tile 15 at
    # runtime. Remove the unlocked fallback instances from this variant.
    sprites = []
    removed = set()
    for row in wii.rows(parts[7], 24, b"\xff"*4):
        t, x, y = unpack_from("<3H", row)
        if t == 55 and (x,y) in coins:
            removed.add((x,y))
        else:
            sprites.append(row)
    blocks = []
    occupied = set()
    prior = set()
    for row in wii.rows(bg, 16, b"\xff\xff"):
        t, x, y, width, height = unpack_from("<5H", row)
        if t == first_object+1 and (x,y) in frozen_coins:
            prior.add((x,y))
            continue
        if t in (53,first_object) and (x,y) in mouths:
            if width != 1 or height != 1:
                raise ValueError("Unexpected block size in 9-7")
            row = pack("<H", first_object)+row[2:]
            occupied.add((x,y))
        blocks.append(row)
    if occupied != mouths or not (removed == coins or prior == frozen_coins):
        raise ValueError("Expected original converted 9-7 positions")
    # Only two ice coins are on a half-grid position in the source. Round
    # both left together to retain adjacency on the native collision grid.
    blocks = [pack("<5H6x", first_object+1, x,y,1,1)
              for x,y in sorted(frozen_coins)] + blocks
    parts[7] = b"".join(sprites)+b"\xff"*4
    files[key+".bin"] = gold.rebuild(parts)
    files[key+"_bgdatL1.bin"] = b"".join(blocks)+b"\xff\xff"
    return gold.sarc(files)


def install(romfs):
    root = Path(romfs)
    if root.resolve() == gold.BASE.resolve():
        raise ValueError("The overlay must be separate from the original Gold dump")
    name = tilepacks.NAMES["Pa2_kori"]
    bank = root / "Unit" / (name+".sarc")
    stage = root / "Course" / "W09-07.sarc"
    unit, first = patch_unit(bank.read_bytes(), name)
    room = patch_course(stage.read_bytes(), name, first)
    for path, data in ((bank,unit), (stage,room)):
        if path.read_bytes() != data:
            path.write_bytes(data)
    print("Wii 9-7 with 147 frozen Munchers and 132 frozen coins")

if __name__=='__main__':
    import sys
    install(Path(sys.argv[1]))
