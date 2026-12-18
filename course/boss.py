"""Keep Wii approach and bonus areas, then use the Gold battle actors and stage data."""
from pathlib import Path
from struct import pack as p, unpack_from as u, pack_into as put
import csv
import os
import wii,gold
from wii import rows

FF=b'\xff'*4
# Preferred native map slots and the corresponding private donor files.
# Two extra tower stages and three airships have no one-to-one 3DS counterpart.
CASTLES={
 '01-24':('7-16',3,'Larry'), '02-24':('1-16',2,'Roy'), '03-24':('8-16',2,'Lemmy'),
 '04-24':('3-16',2,'Wendy'), '05-24':('2-16',2,'Iggy'), '06-24':('4-16',2,'Morton'),
 '07-24':('5-16',2,'Ludwig'), '08-24':('6-16',3,'Bowser')}
TOWERS={f'{w:02}-22':(f'{n}-14',{3:4,4:3}.get(n,2),'Reznor')
        for w,n in enumerate([1,2,3,4,5,6,5,6],1)}
SHIPS={'04-38':('2-14',2,'Reznor'),'06-38':('4-14',3,'Reznor'),'08-38':('6-14',2,'Reznor')}
DONORS={**TOWERS,**CASTLES,**SHIPS}

# Gold's key in Larry's castle normally floats above a platform. The optional
# tower adapter keeps it within reach when the tower's floor is flat instead.
TOWER_FIGHTS = {f"{i:02}-22": CASTLES[f"{i:02}-24"] for i in range(1, 8)}
EXCLUSIVES = {
    "08-22": (241, "Kamek"),
    "04-38": (242, "Bowser Jr. and fireballs"),
    "06-38": (243, "Bowser Jr. clown car duel"),
    "08-38": (244, "Bowser Jr. and spiked bombs"),
}


def exclusive_marker(stage):
    """A normal Gold location tags the custom arena for the native callbacks."""
    return p("<4HB3x", 64, 320, 320, 192, EXCLUSIVES[stage][0])


def arrange_exclusive(stage, parts, out, key):
    """Single-screen encounters with geometry shared with bosses/Core.hpp."""
    mage = stage == "08-22"
    settings = bytearray(parts[1])
    settings[19] = 0  # Normal area. Gold's Reznor AI must not take over.
    parts[1] = bytes(settings)
    parts[2] = bytes(18) + p("<H8x", 15)
    parts[6] = p("<HH12xB7x", 112, 464, 128)
    parts[7] = FF
    # Kamek transforms blocks into ordinary native actors with their own
    # models, physics, hitboxes and Ice Flower behavior.
    parts[8] = b"".join(p("<H2x", n) for n in (135, 139, 145, 186)) if mage else b""
    parts[9] = p("<4H14xB5x", 64, 320, 320, 192, 15)
    parts[10] = exclusive_marker(stage)
    terrain = []
    if mage:
        parts[0] = gold.encode_names(["J_Yougan", "M_Shiro_Boss", "", ""])
        parts[4] = p("<Hhhh16sB3x", 0, 8, 48, 0, b"Boss_Normal", 0)
        terrain.extend([(4096, 4, 30, 20, 1), (4097, 4, 31, 20, 2),
                        (4100, 4, 19, 1, 11), (4099, 23, 19, 1, 11)])
    else:
        from tilepacks import NAMES
        kind = "hikousen2" if stage == "08-38" else "hikousen"
        parts[0] = gold.encode_names(["J_Kihon", NAMES["Pa1_" + kind], NAMES["Pa2_" + kind], ""])
        sky = b"Sora_Night" if stage == "08-38" else b"Sora_Simple"
        parts[4] = p("<Hhhh16sB3x", 0, 0, 0, 0, sky, 0)
        # Wii ship timbers are drawn as two continuous 16-tile strips.
        for x in (4, 20):
            terrain.extend([(4156, x, 30, 16, 1), (4157, x, 31, 16, 1)])
        for x in (4, 23):
            terrain.append((4118, x, 20, 1, 10))
        if stage == "04-38":
            # Reach Junior even after losing the Propeller Suit.
            terrain.extend([(4109, 5, 27, 4, 1), (4109, 19, 27, 4, 1)])
        rear = [(4118, 4, 18, 20, 15), (4128, 8, 20, 12, 2),
                (8197, 8, 22, 12, 8)]
        out[key + "_bgdatL2.bin"] = b"".join(p("<5H6x", *r) for r in rear) + b"\xff\xff"
    out[key + "_bgdatL1.bin"] = b"".join(p("<5H6x", *r) for r in terrain) + b"\xff\xff"
    out[key + ".bin"] = gold.rebuild(parts)


def encounter(stage):
    if os.getenv("TWIN_EXCLUSIVES") == "1" and stage in EXCLUSIVES:
        return "1-14", 2, EXCLUSIVES[stage][1]
    if os.getenv("TWIN_TOWERS") == "1" and stage in TOWER_FIGHTS:
        return TOWER_FIGHTS[stage]
    return DONORS[stage]


def arrange_tower(stage, parts, out, key):
    """Build the introductory encounters separately from the castle rematches."""
    omit = {
        "01-22": {216, 253, 283}, # No shutters, extra platforms or moving pillars.
        "03-22": {10, 143, 299},  # The tower has an ice floor instead of a belt.
        "04-22": {246},           # Wendy floods her castle in the later rematch.
    }.get(stage, set())
    actors = []
    for row in rows(parts[7], 24, FF):
        actor = u("<H", row)[0]
        if actor in omit:
            continue
        if stage == "01-22" and actor == 141:
            # The Wii arena is centered at 512. Wii positions report the tile corner. Gold uses its center.
            row = row[:2] + p("<HH", 760, 480) + row[6:]
        if stage == "01-22" and actor == 30:
            row = row[:2] + p("<H", 560) + row[4:]
        if stage == "02-22" and actor == 212:
            # Roy calls both wall controllers unconditionally on his third
            # hit (USA Gold 0x394c8c). Shift them two tiles outward to keep
            # the tower floor open while both still load with the room.
            x = u("<H", row, 2)[0] + (-32 if row[8] & 1 else 32)
            row = row[:2] + p("<H", x) + row[4:]
        actors.append(row)
    parts[7] = b"".join(actors) + FF
    parts[8] = b"".join(p("<H2x", n) for n in sorted({u("<H", r)[0] for r in actors}))
    # Ludwig's castle has a final vertical cannon hall before his chamber.
    # The tower door feeds the upper corridor. Retain his battle cannons and
    # chains, which the native actor requires to land and shoot his spells.
    if stage == "07-22":
        parts[6] = p("<HH", 432, 448) + parts[6][4:]

    layer = key + "_bgdatL1.bin"
    end = b"\xff\xff"
    terrain = rows(out[layer], 16, end)
    if stage == "01-22":
        # Preserve Larry's native boss event but enter directly on the Wii stage.
        # Entrance coordinates in the course file refer to the top left of a tile.
        import stone_room
        if len(parts[9]) != 28 or {u("<H", r)[0] for r in actors} != {30, 141}:
            raise ValueError("Unexpected first tower controller set")
        stone_room.apply(parts, out, key)
        parts[6] = p("<HH12xB7x", 616, 480, 128)
        parts[9] = p("<4H", *stone_room.TARGET) + parts[9][8:]
        if os.getenv("TWIN_OPENING_VIEW") == "1":
            parts[4] = parts[4][:2] + p("<hh", 0, 64) + parts[4][6:]
        out[key + ".bin"] = gold.rebuild(parts)
        return
    spans = {
        "03-22": [(66, 49, 31, 18)],       # Common slippery blue ice tile.
        "04-22": [(4096, 49, 30, 18)],     # Full floor without the tide.
        "05-22": [(4096, 34, 30, 17)],     # Continuous footing under Iggy's rail.
        "07-22": [(4096, 51, 29, 14)],     # Fill spaces between the launchers.
    }
    for tile, x, y, width in spans.get(stage, ()):
        terrain.append(p("<5H6x", tile, x, y, width, 1))
    out[layer] = b"".join(terrain) + end
    out[key + ".bin"] = gold.rebuild(parts)

def table(path):
    with Path(path).open('w',newline='') as f:
        out=csv.writer(f)
        out.writerow(['stage','preferredSlot','nativeCourse','nativeArea','targetArea','encounter'])
        for stage in sorted(DONORS):
            src,src_i,name=encounter(stage)
            slot='' if stage in SHIPS or stage in ('07-22','08-22') else DONORS[stage][0]
            out.writerow([stage,slot,src,src_i,3 if stage=='08-24' else 2,name])
            if stage=='08-24':out.writerow([stage,slot,src,4,4,'Giant Bowser'])

def shifted(r,offset,n=6144):
    buf=bytearray(r)
    put('>H',buf,offset,u('>H',r,offset)[0]+n)
    return buf

def join_bowser_lobby(inputs):
    """Move the original 3rd area's landing and door to a distinct 2nd zone of area 1.

    These areas share all four Wii tilesets and have no moving paths. The native
    two-part finale then fits within the hardware's four-area limit. Each jump
    still crosses an area boundary, allowing liquid and event state to reset.
    """
    base,ls=inputs[1]
    room,lobby=inputs.pop(3)
    assert base[0]==room[0] and not room[12] and not room[13]
    for i,pos in ((2,16),(4,0),(5,0)):
        row=bytearray(room[i])
        assert len(row)==24
        put('>H',row,pos,1)
        base[i]+=row
    for r in rows(room[6],20):
        row=shifted(r,0)
        row[13]=1
        if row[9]==4:row[9]=3;row[10]=0
        base[6]+=row
    for r in rows(room[7],16,FF):
        row=shifted(r,2)
        row[12]=1
        base[7]=base[7][:-4]+row+FF
    zone=shifted(room[9],0)
    zone[12]=zone[13]=zone[18]=zone[19]=1
    base[9]+=zone
    for r in rows(room[10],12):base[10]+=shifted(r,0)
    for i,layer in lobby.items():
        ls[i]=ls.get(i,b'\xff\xff')[:-2]+b''.join(shifted(r,2,384) for r in rows(layer[:-2],10))+b'\xff\xff'
    # In area 2 preserve the vertical drop, now exiting back into the annex.
    pipe=bytearray(inputs[2][0][6])
    for j in range(0,len(pipe),20):
        if pipe[j+9]==3:pipe[j+9]=1
    inputs[2][0][6]=bytes(pipe)

def configure(stage,area,ctx):
    if stage not in DONORS:return
    doors=[]
    for e in ctx['entrances']:
        if stage in SHIPS:
            # The original ship script starts below the deck. Spawn on the
            # first plank instead, because 3DS has no corresponding script.
            if e['id']==0:
                x,y={'04-38':(28,39),'06-38':(20,57),'08-38':(25,41)}[stage]
                e.update(x=x*16,y=y*16,type=0,flags=128)
            if stage=='04-38' and e['id']==1:e.update(type=3,flags=0)
            if e['id']==(9 if stage=='04-38' else 1):
                e.update(type=3,destarea=2,destid=0,flags=0)
                if stage=='04-38':
                    e.update(x=6384,y=672)
                    ctx.setdefault('bossPipe',[]).append((e['x']//16,e['y']//16))
            continue
        target=3 if stage=='08-24' else 2
        if e['destarea']==target:
            e.update(destid=0,type=15,flags=0)
            actor=72 if stage=='08-24' else 70 if stage in CASTLES else 75
            doors.append((e,actor))
    if doors:ctx['bossDoors']=doors

def finish(ctx,recs):
    for e,actor in ctx.get('bossDoors',[]):
        x=e['x']-(32 if actor==72 else 16)
        y=e['y']-(64 if actor==72 else 48)
        z=e['zone']
        matches=[i for i,r in enumerate(recs) if u('<H',r)[0]==actor and r[16]==z and
                 abs(u('<H',r,2)[0]-x)<=48 and abs(u('<H',r,4)[0]-y)<=48]
        door=p('<HHH10xB7x',actor,x,y,z)
        if matches:recs[matches[0]]=door
        else:recs.append(door)
    for x,y in ctx.get('bossPipe',[]):
        l=ctx['native_layers']
        l[1]=l.get(1,b'\xff\xff')[:-2]+p('<5H6x',75,x,y,2,4)+b'\xff\xff'

def donor(stage,i):
    source,j,name=encounter(stage)
    if i==4:j=4
    files=gold.load_gold(gold.COURSES/(source+'.sarc'))
    root=f'course/course{j}'
    key=f'course/course{i}'
    out={key+k[len(root):]:v for k,v in files.items() if k.startswith(root)}
    parts=gold.blocks(out[key+'.bin'])
    if stage in EXCLUSIVES and encounter(stage) != DONORS[stage]:
        arrange_exclusive(stage, parts, out, key)
    if stage in TOWER_FIGHTS and encounter(stage) != DONORS[stage]:
        arrange_tower(stage, parts, out, key)
    if stage == '01-24' and i == 2 and os.getenv("TWIN_LARRY_BLOCKS") == "1":
        import larry_room
        larry_room.apply(parts, out, key)
        out[key+'.bin'] = gold.rebuild(parts)
    if stage == '01-24' and i == 2 and os.getenv("TWIN_OPENING_VIEW") == "1":
        # Keep the two-model boss cues and terrain in the private course archive.
        # Only the World 1 rematch uses the brick hall, never the tower fight.
        layers = list(rows(parts[4], 28))
        if not layers or any(row[8:24].rstrip(b'\0') != b'Boss_Normal' for row in layers):
            raise ValueError("Unexpected first castle battle backdrop")
        parts[4] = b''.join(row[:8] + p('<16s', b'WBrickCourt') + row[24:] for row in layers)
        out[key+'.bin'] = gold.rebuild(parts)
    if stage=='08-24' and j==3:
        # The third coin was on the Wii chase route. Place it over the
        # native approach, 4.5 blocks above the first bridge in this room.
        # The Wii lobby already has a midpoint. The second Gold marker at
        # the base of the stairs would overwrite the lobby restart position.
        recs=[r for r in rows(parts[7],24,FF) if u('<H',r)[0]!=52]
        recs.append(p('<HHH2xI12x',219,1696,568,2<<12))
        parts[7]=b''.join(recs)+FF
        parts[8]=b''.join(p('<H2x',v) for v in sorted(set(u('<H',r)[0] for r in recs)))
        out[key+'.bin']=gold.rebuild(parts)
    donor_name=source+' area '+str(j)
    bgs={u('<H',r)[0]:r for r in rows(parts[4],28)}
    audit=[]
    for z in rows(parts[9],28):
        r=bgs[z[24]]
        y,x=u('<hh',r,2)
        audit.append(dict(zone=z[12],native=r[8:24].split(b'\0')[0].decode('ascii'),
                          music=z[22],parallax=r[24],offsetX=x,offsetY=y,donor=donor_name))
    return out,dict(backgrounds=audit,nativeBattle=name,donor=donor_name,spriteCount=len(parts[7])//24)
