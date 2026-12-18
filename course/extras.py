"""Small side courses and special-room links for the local campaign."""
from pathlib import Path
from struct import pack as p,unpack_from as u,pack_into as put
from collections import Counter
import os
import wii,gold
from wii import rows
import backgrounds

FF=b'\xff'*4
def tile(t,x,y,width=1,height=1):
    return p('<5H6x',t,x,y,width,height)
def actor(t,x,y,zone=0,f=0,ev=0,settings=0):
    return p('<3HBBI4xB7x',t,x,y,f,ev,settings,zone)
def actors(parts,records):
    parts[7]=b''.join(sorted(records,key=lambda r:r[16]))+FF
    parts[8]=b''.join(p('<H2x',t)for t in sorted({u('<H',r)[0]for r in records}))
def entry(x,y,ident,kind=0,zone=0,area=0,dest=0,flags=0):
    return p('<HH4xBBBBxB2xH6x',x,y,ident,area,dest,kind,zone,flags)


# Gold resolves directional pipes at the tile where the player enters. A few
# source entries instead describe the adjacent tile, use a scripted transfer,
# or face the opposite direction to the solid pipe present in the room.
MOUTH_FIXES = {
    ("02-05", 2, 1): dict(type=4),
    ("05-04", 1, 3): dict(x=315 * 16),
    ("06-38", 1, 3): dict(type=3),
    ("06-38", 1, 5): dict(type=4),
    ("09-02", 1, 2): dict(y=43 * 16),
    ("09-05", 1, 2): dict(type=4),
}

# Gold clamps its camera before the apex of these optional climbs. Keep the
# source pickups, pipe tops and floor cutoffs intact while revealing the coins.
STAR_CEILINGS = {
    ("01-02", 2, 1): 944,
    ("06-04", 2, 0): 400,
    ("07-24", 1, 0): 320,
    ("08-01", 1, 0): 688,
}

# These ledges replace temporary support from Wii-only course mechanisms.
LANDINGS = {
    ("03-03", 3): [(255, 31, 4)],
    ("04-05", 1): [(255, 46, 4)],
    ("05-01", 1): [(451, 26, 3)],
    ("06-22", 1): [(27, 27, 4)],
    ("07-02", 1): [(211, 21, 2), (239, 22, 3)],
    ("07-04", 1): [(379, 24, 4), (275, 72, 4)],
    ("08-06", 1): [(37, 87, 4)],
    ("09-02", 1): [(154, 45, 3)],
    ("09-03", 1): [(224, 26, 4)],
    ("09-04", 1): [(237, 43, 3)],
    ("09-05", 1): [(17, 76, 4)],
}

def align_mushroom_grass(stage, area, ctx, actors):
    """Seat the one-cell flowers and grass on Gold's lower mushroom cap."""
    if area != 1 or stage not in ("01-05", "07-03"):
        return 0
    caps = []
    for actor in actors:
        kind, x, y = u("<3H", actor)
        if kind == 124:
            width = 3 + ((u("<I", actor, 8)[0] >> 12) & 15)
            caps.append((x, y, width))
    if not caps:
        return 0
    layers = ctx["native_layers"]
    terrain = bytearray(layers[1])
    moved = 0
    low, high = (0x1029, 0x1033) if stage == "01-05" else (0x101F, 0x1029)
    for pos in range(0, len(terrain) - 2, 16):
        kind, x, y, w, h = u("<5H", terrain, pos)
        if not (low <= kind <= high and w == h == 1):
            continue
        if any((y + 2) * 16 == top and abs(x * 16 + 8 - cx) <= width * 8
               for cx, top, width in caps):
            put("<H", terrain, pos + 4, y + 1)
            moved += 1
    layers[1] = bytes(terrain)
    return moved


def mini_tunnels(ctx, actors, changes):
    """Pair the six side gates with their pipe covers and native rear pickups."""
    layers = ctx["native_layers"]
    objects = rows(layers[1][:-2], 16)
    # x, width, first half of a paired horizontal pipe
    spans = ((49, 4, 2), (73, 6, 2), (79, 6, 2), (255, 9, 4))
    shell = {tile(77, x, 45, left, 2) for x, _, left in spans}
    shell.update(tile(78, x + left, 45, width - left, 2) for x, width, left in spans)
    # These solid markers and the hidden block are used by the plain
    # conversion. The layer gate and the stationary 1-Up replace them.
    markers = {tile(74, x, 45) for x in (49, 52, 73, 84, 255, 263)}
    markers.add(tile(8, 79, 45))
    if any(objects.count(obj) != 1 for obj in shell | markers):
        raise ValueError("01-03 Mini gates require the original horizontal pipe layout")
    warp, = [i for i, row in enumerate(actors) if u("<3H", row) == (22, 4144, 720)]
    # Preserve the zone, layer and native pickups.
    # The one-cell warp is entered while walking through the last tunnel.
    row = actors[warp]
    actors[warp] = row[:8] + p("<I", 0x0115) + row[12:]
    layers[1] = b"".join(obj for obj in objects if obj not in markers) + b"\xff\xff"
    layers[0] = b"".join(obj for obj in objects if obj in shell) + layers.get(0, b"\xff\xff")
    changes.append(dict(entry=5, miniPassages=3, hiddenLife=[1256, 720]))



def adapt_transfers(stage, area, ctx, actors):
    """Resolve special transfers after all sprite and tile adapters finish."""
    changes = []
    moved = align_mushroom_grass(stage, area, ctx, actors)
    if moved:
        changes.append(dict(mushroomDecorations=moved))
    for zone in ctx.get("zones", ()):
        if (stage, area, zone["id"]) == ("01-01", 1, 0) and zone["x"] == 528:
            # The Wii's camera starts beside the castle. Gold centers the
            # player instead when given the full offscreen scenery margin.
            # Allow the opening's wider native view to include the parapet.
            inset = 104 if backgrounds.opening_view() else 144
            zone["x"] += inset
            zone["w"] -= inset
            changes.append(dict(zone=0, origin=zone["x"]))
        top = STAR_CEILINGS.get((stage, area, zone["id"]))
        if top is not None and top < zone["y"]:
            zone["h"] += zone["y"] - top
            zone["y"] = top
            changes.append(dict(zone=zone["id"], ceiling=top))
    for e in ctx["entrances"]:
        key = (stage, area, e["id"])
        edits = MOUTH_FIXES.get(key)
        if edits:
            e.update(edits)
            changes.append(dict(entry=e["id"], **edits))
        if key == ("06-02", 1, 7):
            # This unused opening-room link has no source trigger. The cave
            # remains accessible by the actual bonus pipe in area 4.
            e["flags"] |= 128
            changes.append(dict(entry=7, arrivalOnly=True))
        if key in (("04-21", 1, 1), ("04-21", 1, 2)):
            e["type"] = 2
            changes.append(dict(entry=e["id"], type=2))
    for x, y, width in LANDINGS.get((stage, area), ()):
        ctx.setdefault("extraTiles", []).append(tile(54, x, y, width))
        changes.append(dict(ledge=[x, y, width]))
    if area == 1 and stage in ("04-38", "06-38"):
        # A spent coin block stays solid on Gold. Preserve its reward in the
        # adjacent wall so a ground pound can clear both columns of the pipe.
        kind, x, y = (18, 199, 40) if stage == "04-38" else (17, 149, 58)
        layers = ctx["native_layers"]
        objects = rows(layers[1][:-2], 16)
        for index, row in enumerate(objects):
            if u("<5H", row) == (kind, x, y, 1, 1):
                objects[index] = tile(kind, x - 1, y)
                layers[1] = b"".join(objects) + b"\xff\xff"
                changes.append(dict(entry=3, coinBlock=[kind, x - 1, y]))
                break
    if (stage, area) == ("01-03", 1) and os.getenv("TWIN_SECRETS") == "1":
        mini_tunnels(ctx, actors, changes)
    elif (stage, area) == ("01-03", 1):
        # The foreground hides a one-tile shaft between the opposing pipes.
        # Leave that tile unoccupied and trigger the warp only when falling.
        layers = ctx["native_layers"]
        objects = rows(layers[1][:-2], 16)
        for index, row in enumerate(objects):
            if u("<5H", row) == (78, 259, 45, 5, 2):
                objects[index] = tile(78, 260, 45, 4, 2)
                layers[1] = b"".join(objects) + b"\xff\xff"
                changes.append(dict(entry=5, shaft=[259, 45, 1, 2]))
                break
        for index, row in enumerate(actors):
            if u("<3H", row) == (22, 4144, 720):
                settings = (2 << 16) | (1 << 8) | (2 << 4) | 5
                actors[index] = row[:8] + p("<I", settings) + row[12:]
                break
    if (stage, area) == ("08-38", 1):
        # The original moving blaster at the end of the first airship turns
        # into a warp. A static Gold blaster cannot perform this transition.
        actors[:] = [a for a in actors if u("<3H", a) != (115, 3984, 640)]
        ctx.setdefault("extraTiles", []).append(tile(75, 249, 35, 2, 6))
        changes.append(dict(entry=3, pipe=[249, 35, 2, 6]))
    if changes:
        ctx["stats"]["transferAdjustments"] = changes


def sky_gate(stage):
    return stage == "07-24" and os.getenv("TWIN_SKY_GATE") == "1"


def crosslinks(stage,area,ctx):
    if (stage,area)==('07-24',1):
        # The high branch from 7-6 drops the player into a separate room.
        # Without map support, provide a connection from the main hallway.
        for e in ctx['entrances']:
            if e['id']==32 and not sky_gate(stage):
                e.update(type=3,x=3952,y=608,destarea=0,destid=4,flags=0)
                ctx.setdefault('extraTiles',[]).append(tile(75,247,38,2,2))
            if e['id']==4:e.update(type=0 if sky_gate(stage) else 7,y=400,flags=128)
    if (stage,area)==('01-20',1):
        # The archived tower bonus has no incoming link in Coin Battle mode.
        ctx['entrances'].append(dict(x=464,y=448,cx=0,cy=0,id=2,type=3,zone=0,destarea=3,
                                     destid=2,flags=0,layer=0,order=0))
        ctx.setdefault('extraTiles',[]).append(tile(75,29,28,2,4))
    if (stage,area)==('01-20',3):
        for e in ctx['entrances']:
            if e['id']==4:e.update(destarea=2,destid=1,flags=0)
    if (stage,area)==('02-20',1):
        for ident,x,y,dest,flags in ((1,81,41,1,128),(2,63,43,0,0)):
            ctx['entrances'].append(dict(x=16*x,y=16*y,cx=0,cy=0,id=ident,type=3,zone=0,destarea=2,
                                         destid=dest,flags=flags,layer=0,order=0))
    if (stage,area)==('02-20',2):
        for e in ctx['entrances']:
            if e['id']==0:e.update(type=7,y=544,flags=128)

def house(stage,output,stats,house_type):
    """Preserve Wii foyer geometry, opening the corresponding Gold activity."""
    world=int(stage[:2])
    main='course/course1.bin'
    parts=gold.blocks(output[main])
    z=parts[9][12]
    ex=rows(parts[6],24)
    x,y=u('<HH',ex[0])
    # Star houses have the prize and Toad in the same room as the entrance.
    if house_type==1:
        data=bytearray(parts[1]);data[18]=2;data[16]=2
        parts[1]=bytes(data)
        parts[6]=(entry(x+64,y,0,zone=z,flags=128)+entry(x+80,y,1,zone=z,flags=128)+
                   entry(x,y,2,kind=2,zone=z,dest=2,flags=16))
        actors(parts,[actor(251,x+144,y,z,settings=7<<28),actor(287,x,y-32,z),actor(296,x+240,y,z)])
        parts[9]=parts[9][:22]+bytes([23])+parts[9][23:]
        parts[15]=parts[16]=b''
        stats[1]['backgrounds'][0]['music']=23
        stats[1]['activity']='Star chest'
    else:
        # Wii houses used a card game or multiplayer balloons. Both are tied
        # to Wii-only mode code. Preserve the entry and native reward category.
        action='1-Up challenge' if house_type==3 else 'Power-up challenge'
        choices={2:['1-19','1-20','2-18','2-20'],3:['1-18','1-21','2-19']}[house_type]
        src=choices[(world+int(stage[3:]))%len(choices)]
        donor=gold.load_gold(gold.COURSES/(src+'.sarc'))
        for k in list(output):
            if k.startswith('course/course2'):del output[k]
        for k,v in donor.items():
            output[k.replace('course1','course2')]=v
        data=gold.blocks(output['course/course2.bin'])
        data[4]=data[4][:8]+p('<16s',backgrounds.HOUSES[world-1].encode('ascii'))+data[4][24:]
        output['course/course2.bin']=gold.rebuild(data)
        door=next(r for r in ex if r[9]==2)
        dx,dy=u('<2H',door)
        # Enter on the native interior spawn. Its exit door (2) immediately
        # returns to the map when selected as the arrival point.
        parts[6]=ex[0]+entry(dx,dy,door[8],kind=2,zone=z,area=2,dest=0)
        actors(parts,[actor(69,dx,dy-32,z)])
        parts[15]=parts[16]=b''
        stats[1]['activity']=action+' foyer'
        stats[2]={'activity':action,'donor':src,'spriteCount':len(data[7])//24,
                  'backgrounds':[dict(zone=data[9][12],native=backgrounds.HOUSES[world-1],music=data[9][22],
                                      offsetX=0,offsetY=0,parallax=data[4][24],donor=src+' area 1')]}
    output[main]=gold.rebuild(parts)

def ambush(stage,output,stats,source):
    """Retain the eight Wii token positions and the original ambush layout."""
    main='course/course1.bin'
    parts=gold.blocks(output[main])
    z=parts[9][12]
    x,y,w,h=u('<4H',parts[9]);sx,sy=u('<2H',parts[6])
    if stage=='03-34':
        sx=440
        parts[6]=p('<H',sx)+parts[6][2:]
    start_y=max(y+32,sy)
    src=rows(source[7],16,FF)
    recs=[r for r in rows(parts[7],24,FF) if u('<H',r)[0] not in (251,22,205,61)]
    if stage=='03-35':
        # The rightmost Fire Bro jumps straight through the exit pipe in
        # this compact room. Keep its spring and patrol to the left instead.
        for i,r in enumerate(recs):
            t,ax,ay=u('<3H',r)
            if t in (32,106) and ax==696:
                recs[i]=r[:2]+p('<H',624)+r[4:]
    tokens=[u('>HH',r,2) for r in src if u('>H',r)[0]==185]
    assert len(tokens)==8
    # A native ring and eight red coins replace the Wii-only collectible.
    recs.append(actor(205,sx-8,start_y-16,z,f=1))
    for tx,ty in tokens:recs.append(actor(61,tx,ty,z,f=1))
    # The Wii-only exit cutscene is unavailable on Gold. A pipe at the
    # right edge takes the player from this arena to a short goal room.
    px=(x+w)//16-4;py=(y+h)//16-6
    layer='course/course1_bgdatL1.bin'
    # In World 1, re-use the middle pipe of the existing stack. The other
    # exceptions avoid a cave ceiling, a pier edge and a raised lava bank.
    if stage.startswith('01-'):
        # Wii's vertical margins push the floor below the Gold viewport.
        # Track the lower ring coins and the pipe bank as the player drops.
        parts[2]=p('<ii',0,0)+parts[2][8:]
        py=24
    else:
        if stage=='02-35':px=33
        if stage.startswith('04-'):px=41
        if stage in ('08-33','08-35'):py=24
        output[layer]=output[layer][:-2]+tile(75,px,py,2,6)+b'\xff\xff'
    parts[6]+=entry(px*16,py*16,1,kind=3,zone=z,area=2,dest=0)
    actors(parts,recs)
    parts[15]=parts[16]=b''
    output[main]=gold.rebuild(parts)
    out=[b'']*17
    for idx in [0,1,3,4,5]:out[idx]=parts[idx]
    if not gold.names(out[0])[1]:
        # The original sky ambush uses only floating platforms. Give its
        # independent clear room the campaign's grass bank for solid ground.
        banks=gold.names(out[0])
        from tiles import tilepacks
        banks[1]=tilepacks.NAMES["Pa1_nohara"]
        out[0]=gold.encode_names(banks)
    out[2]=p('<4iHH8x',0,0,0,0,0,15)
    out[6]=entry(352,432,0,kind=3,flags=128)
    actors(out,[actor(97,784,336)])
    out[9]=p('<4H13xBB5x',256,272,1056,256,1,parts[9][22])
    out[15]=p('<HHH6x',1,0,2)
    out[16]=p('<HH16xHH16x',368,496,800,496)
    # The goal room uses the original world's terrain bank.
    output['course/course2.bin']=gold.rebuild(out)
    output['course/course2_bgdatL1.bin']=(tile(4096,15,31,69,1)+tile(4097,15,32,69,3)+
                                         tile(75,22,27,2,4)+b'\xff\xff')
    stats[1]['activity']='Eight-token ambush adapted to a native red ring'
    stats[1]['ambush']=ambush_data(output)
    stats[2]=dict(activity='Ambush goal room',spriteCount=1,
                  backgrounds=[dict(stats[1]['backgrounds'][0],zone=0,donor='goal room')])

def cannon(stage,output,stats):
    """Splice a native cannon sprint onto the original Wii approach and launch pad."""
    world=int(stage[:2])
    src=('1-24','7-24','8-24','3-24','3-24','7-24')[world-1]
    donor=gold.load_gold(gold.COURSES/(src+'.sarc'))
    main='course/course1.bin'
    parts=gold.blocks(output[main])
    native=gold.blocks(donor[main])
    cannon=next(r for r in rows(native[7],24,FF)if u('<H',r)[0]==294)
    x,y=u('<HH',cannon,2)
    dx=928-x;dy=656-y
    def move(r,off,div=1):
        buf=bytearray(r)
        xx,yy=u('<HH',r,off)
        put('<HH',buf,off,xx+dx//div,yy+dy//div)
        return bytes(buf)
    orig=[r for r in rows(parts[7],24,FF) if u('<H',r)[0]in (109,55) and u('<H',r,2)[0]<1050]
    recs=orig+[move(r,2)for r in rows(native[7],24,FF) if u('<H',r)[0]!=274]
    actors(parts,recs)
    parts[10]=b''.join(move(r,0)for r in rows(native[10],12))
    parts[1]=native[1]
    parts[2]=native[2]
    zx,zy,zw,zh=u('<4H',parts[9])
    far=dx+sum(u('<4H',native[9])[::2])
    zone=bytearray(native[9])
    put('<4H',zone,0,zx,zy,far-zx,zh)
    parts[9]=bytes(zone)
    parts[15]=native[15]
    parts[16]=b''.join(move(r,0)for r in rows(native[16],20))
    # In 1-W, t434 stood in a five-tile shaft at x58. The smaller
    # native t294 pedestal spans x56..60. Preserve the Wii stairs through
    # x55 and take the complete socket from the same Gold room as the gun.
    join=56 if world==1 else 62
    for layer in (0,1,2):
        key=f'course/course1_bgdatL{layer}.bin'
        if key not in output and key not in donor:continue
        result=bytearray()
        for r in rows(output.get(key,b'')[:-2],16):
            obj,xx,yy,c,h=u('<5H',r)
            if xx>=join:continue
            result+=tile(obj,xx,yy,min(c,join-xx),h)
        # 3DS post-launch terrain uses M_WarpZone. Its solid, top-edge and
        # fill masks all have equivalents in the original Wii terrain bank.
        for r in rows(donor.get(key,b'')[:-2],16):
            obj,xx,yy,c,h=u('<5H',move(r,2,16))
            if xx+c<=join:continue
            if world==1 and xx==61 and obj in (0x100e,0x1011):
                # Right socket rim and inner corner in Pa1_nohara.
                obj=0x1005 if obj==0x100e else 0x100a
            elif obj>=4096:
                offset=obj-4096
                top=offset in (0,5,6,10,12,14,15,16,17,18,20,22,23,24,25,26,27,29,31,32,33,34,36,38,39)
                if offset>=40:continue
                obj=4096 if top else 4097
            lo=max(join,xx)
            result+=tile(obj,lo,yy,xx+c-lo,h)
        if world==1 and layer==1:
            # Gold's flat run stops at y46. The Wii camera can see four
            # rows lower, so close the underside up to the first cliff.
            result+=tile(0x1001,56,46,82,6)
        if result:output[key]=bytes(result)+b'\xff\xff'
        else:output.pop(key,None)
    output[main]=gold.rebuild(parts)
    stats[1]['activity']='Wii Warp Cannon approach with native sprint'
    stats[1]['donor']=src
    stats[1]['backgrounds'][0]['music']=20

def finish(stage,output,stats,inputs):
    number=int(stage[3:])
    if 26<=number<=29:house(stage,output,stats,inputs[1][0][1][18])
    elif 33<=number<=35:ambush(stage,output,stats,inputs[1][0])
    elif number==36:cannon(stage,output,stats)


def ambush_data(output):
    """Read final native coordinates after the adapter and activity passes."""
    area = gold.blocks(output["course/course1.bin"])
    sprites = rows(area[7], 24, FF)
    rings = [r for r in sprites if u("<H", r)[0] == 205]
    coins = [r for r in sprites if u("<H", r)[0] == 61]
    door = next(r for r in rows(area[6], 24) if r[9] == 2 and r[11] == 3)
    start = next(r for r in rows(area[6], 24) if r[8] == area[1][16])
    if len(rings) != 1 or len(coins) != 8 or any(r[6] != rings[0][6] for r in coins):
        raise ValueError("Each ambush requires one ring and exactly eight linked coins")
    ring = rings[0]
    return dict(
        zone=ring[16], event=ring[6], start=u("<HH", start),
        ring=u("<HH", ring, 2), pipe=u("<HH", door), pipeEntry=door[8],
        coins=[u("<HH", row, 2) for row in coins],
    )


def audit_ambushes(path, reports):
    """Write one row per arena in the same order as its Gold sprite list."""
    import csv

    with Path(path).open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream)
        header = ["stage", "area", "zone", "event", "startX", "startY", "ringX", "ringY",
                  "pipeX", "pipeY", "pipeEntry"]
        header += [f"coin{i}{axis}" for i in range(1, 9) for axis in ("X", "Y")]
        writer.writerow(header)
        for stage, areas in sorted(reports.items()):
            a = areas[1].get("ambush")
            if a is None:
                continue
            row = [stage, 1, a["zone"], a["event"], *a["start"], *a["ring"],
                   *a["pipe"], a["pipeEntry"]]
            writer.writerow(row + [coord for pair in a["coins"] for coord in pair])
