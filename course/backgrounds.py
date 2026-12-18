"""Map each two-layer Wii scene to a private native Gold distant-view model."""
from collections import Counter
from pathlib import Path
from struct import pack as p, unpack_from as u
import csv
import os
from wii import rows
from gold import names,BASE

# Tables checked against reggiedata/{bga,bgb,music}.txt and
# coinkiller_data/{backgrounds/backgroundnames,musicids}.txt.
MUSIC={0:0,1:1,2:2,3:3,4:4,5:11,6:5,7:6,8:7,9:12,10:13,11:13,12:14,
       13:17,14:15,15:16,16:21,17:16,18:10,19:4,20:9,21:8,22:1,23:24,24:17,
       25:18,26:18,27:24}
BGS={0x01:'Nohara',0x02:'Toride',0x03:'Chika',0x04:'Sabaku',0x05:'Suichu',
     0x06:'Jungle',0x07:'Setsugen',0x08:'Sabaku_Chika',0x09:'Cave',0x0a:'Gake',
     0x0b:'Sora_Shita',0x0c:'Kazan_soto',0x0d:'Kazan_Shita',0x0e:'Shiro',0x0f:'Obake',
     0x10:'Kaigan',0x31:'Koopa_Last',0x33:'Chika',0x34:'Shiro',0x3e:'Nohara_Castle',
     0x3f:'Obake_Soto',0x40:'Shiro_Yogan',0x43:'Gake',0x45:'Sora_Kinoko',
     0x46:'Sabaku',0x4d:'Suichu',0x4f:'Toride',0x50:'Toride_Blue',0x51:'Toride',
     0x52:'Sora_Shita',0x53:'Sora_Simple',0x54:'Sora',0x55:'Sora_Night',
     0x57:'Sora_KinokoSnow',0x58:'Sora_Ue',0x59:'Koopa',0xa4:'Nohara_Endroll',
     0xa5:'Kazan_Ue',0x5a:'Boss_Normal',0x41:'Boss_Iggy',0x42:'Boss_Wendy',
     0x2a:'Boss_Normal',0x44:'Boss_Normal'}
HOUSES=('Kinopio_Normal','Kinopio_W2','Kinopio_W4','Kinopio_W3','Kinopio_W3B',
        'Kinopio_W7','Kinopio_W5','Kinopio_W6','Kinopio_W9')
def available_models(folder):
    """Gold references each dv_ model with a short suffix in a 16-byte field."""
    return {x.stem[3:] for x in folder.glob("dv_*.bcres") if x.is_file()}


STOCK = available_models(BASE / "Model" / "Distant_View")
_backdrops = os.getenv("NSMB_DUAL_BACKDROPS")
OVERRIDES = available_models(Path(_backdrops).expanduser()) if _backdrops else set()
NATIVE = STOCK | OVERRIDES


def validate_model(name):
    if not name or len(name.encode("ascii")) > 15 or "\0" in name:
        raise ValueError(f"Invalid Distant_View model name {name!r}")
    if STOCK and name not in NATIVE:
        raise ValueError("No available Distant_View model " + name)

MODEL_ALIASES = {
    ("Nohara", 0x0102, 0x0102): "WGrass",
    ("Chika", 0x0302, 0x0302): "WCave",
    ("Suichu", 0x0502, 0x0502): "WCoral",
    ("Suichu", 0x4D02, 0x4D02): "WCoral",
    ("Kaigan", 0x1002, 0x1002): "WBeach",
    ("Gake", 0x0A02, 0x0A02): "WRok",
    ("Setsugen", 0x0702, 0x0702): "WSnowTop",
    ("Kazan_soto", 0x0C02, 0x0C02): "WFirePeaks",
    ("Sabaku", 0x0402, 0x0402): "WDunes",
    ("Jungle", 0x0602, 0x0602): "WGrove",
}


def opening_view():
    if os.getenv("TWIN_OPENING_VIEW") != "1":
        return False
    if not {"WStart_Castle", "WDeep", "WVein", "WEntry", "WPlain", "WField", "WCloud", "WStone",
            "WShore", "WIslet", "WReefs", "WAtoll", "WSky", "WAir", "WSix",
            "WCastleFire", "WBrickCourt", "WKeep"} <= OVERRIDES:
        raise ValueError("Build the opening scenery before generating courses")
    return True


def replacement(stage, name, foreground, background, zone=None, area=None):
    """Use an optional local conversion without changing the Gold camera settings."""
    if stage == "01-01" and opening_view():
        if (name, foreground, background) == ("Nohara_Castle", 0x102, 0x102):
            return "WStart_Castle"
        if (name, foreground, background) == ("Chika", 0x302, 0x302):
            return "WDeep"
    if stage == "01-02" and opening_view():
        if (name, foreground, background) == ("Nohara", 0x102, 0x102) and zone in (0,2):
            return "WEntry" if zone == 0 else "WPlain"
        if (name, foreground, background) == ("Chika", 0x302, 0x302):
            # Both vaults retain vertical travel, including the falling Star Coin.
            return "WVein"
    if stage == "01-03" and opening_view():
        if (name, foreground, background) == ("Nohara", 0x102, 0x102) and area in (1, 3):
            return "WField" if area == 1 else "WCloud"
        if (name, foreground, background) == ("Chika", 0x302, 0x302) and area == 2:
            return "WVein"
    if stage == "01-04" and opening_view():
        if area == 1 and (name, foreground, background) == ("Nohara", 0x102, 0x102):
            return "WShore" if zone == 0 else "WIslet"
        if area == 2 and (name, foreground, background) == ("Suichu", 0x4D02, 0x4D02):
            return "WReefs"
        if area == 2 and (name, foreground, background) == ("Suichu", 0x502, 0x502):
            return "WAtoll"
    if stage == "01-05" and opening_view():
        if area == 1 and (name, foreground, background) == ("Sora_Kinoko", 0x4502, 0x4502):
            return "WSky"
        if area == 2 and (name, foreground, background) == ("Sora_Block_Ue", 0x5202, 0x5202):
            return "WAir"
    if stage == "01-06" and opening_view():
        if area == 1 and (name, foreground, background) == ("Nohara", 0x102, 0x102):
            return "WField"
        if area == 2 and (name, foreground, background) == ("Chika", 0x302, 0x302):
            return "WDeep"
        if area == 3 and (name, foreground, background) == ("Sora_Block_Ue", 0x5202, 0x5202):
            return "WSix"
    if stage == "01-22" and area == 1 and opening_view():
        if (name, foreground, background) == ("Toride", 0x202, 0x202):
            return "WStone"
    if stage == "01-24" and opening_view():
        if area == 1 and (name, foreground, background) == ("Shiro_Yogan", 0x4002, 0x4002):
            return "WCastleFire"
        if area == 3 and (name, foreground, background) == ("Shiro", 0x3402, 0x3402):
            return "WKeep"
    if stage == "01-40":
        return name
    candidate = MODEL_ALIASES.get((name, foreground, background))
    return candidate if candidate in OVERRIDES else name


def scene(stage,area,theme,front,back,music,shade,height):
    world=int(stage[:2])
    a=front>>8 or back>>8
    if theme in ('KinokoHouse','MG_house'):return HOUSES[world-1]
    if stage=='01-01' and a==1:return 'Nohara_Castle'
    if stage=='01-40':return 'Nohara_Castle'
    if stage=='08-04' and music==2:return 'Suichu'
    if theme.startswith('hikousen'):
        if music==17:return 'Boss_Normal'
        return {'04-38':'Sora_Simple','06-38':'Gake_Evening_Ue','08-38':'Sora_Night'}[stage]
    if theme=='shiro_koopa':return 'Koopa_Last' if a==0x31 else 'Koopa'
    if theme=='shiro_sora':return 'SkyTower'
    if theme.startswith('toride_boss'):return 'Boss_Buibui'
    if theme=='toride_soto':return 'SkyTower_Ue' if height>640 else 'SkyTower'
    if theme=='toride_yogan':return 'Toride_Yogan'
    if theme=='korichika':return 'Cave' if a==9 else 'Iseki_Kori'
    if theme=='setsugen':
        if a==6 and back>>8==7:return 'Setsugen'
        if a in (0x52,0x57,0x0b):return 'Sora_KinokoSnow'
    if theme=='obake':return 'Obake_Low' if shade in (35,36,48) else 'Obake'
    if a==8:
        if music==8:return 'Kazan_Shita'
        if theme=='sabaku':return 'Iseki_Chika'
    if a==0x0c and height>800:return 'Kazan_Ue'
    if a==0x52 and music==12:return 'Sora_Block_Ue'
    if a==0x45 and world==9:return 'Sora_Kinoko_Ue'
    if a==0x10 and theme=='gake':return 'Kaigan_Naname'
    if a==0x43 and world==6:return 'Gake_Evening'
    if a==0x54 and height>700:return 'Sora_Ue'
    if a==0x0a and world==9:return 'Gake_Evening'
    if a==0x06 and back>>8==0x4e:return 'Jungle_Kaigan'
    if not a and music==2:return 'Chika'
    if not a and music==1:return 'Nohara'
    return BGS[a]

def selected(row):
    ids=u('>3H',row,10)
    for i in (1,0,2):
        if ids[i] not in (0,1,10):return ids[i]
    return 0

def describe(stage,area,b,z):
    theme=names(b[0])[1][4:]
    source=next(v for v in rows(b[9],24) if v[12]==z['id'])
    records=[next(v for v in rows(b[k],24) if u('>H',v)[0]==source[k+14]) for k in (4,5)]
    a,c=map(selected,records)
    name=scene(stage,area,theme,a,c,source[22],source[17],z['h'])
    validate_model(name)
    # Native modes 0/1 retain both parallax axes. Mode 3 fixes the horizon
    # when the Wii source has horizontal-only motion and an outdoor waterline.
    speed_y,speed_x,off_y,off_x=u('>4h',records[0],2)
    mode=0
    if name in ('Kaigan','Sabaku','Kazan_Shita') and speed_y==0 and speed_x:mode=3
    # Wii and Gold distant views have different reference origins. Do not carry
    # over large asset-specific shifts into an unrelated 3DS model.
    dx=dy=0
    if name in ('Chika','Cave','Iseki_Chika','Sabaku_Chika','Suichu') and abs(off_y)<=48 and off_y:
        dy=off_y;mode=1
    name = replacement(stage, name, a, c, z["id"], area)
    validate_model(name)
    return dict(zone=z['id'],sourceTheme=theme,sourceA=f'{a:04X}',sourceB=f'{c:04X}',
                sourceMusic=source[22],sourceShade=source[17],native=name,music=MUSIC[source[22]],
                parallax=mode,offsetX=dx,offsetY=dy)

def encode(ctx,stage,area,b):
    zdata=bytearray()
    backgrounds=bytearray()
    audit=ctx['stats']['backgrounds']=[]
    indices={}
    for z in ctx['zones']:
        d=describe(stage,area,b,z)
        if ctx.get('background'):d['native']=ctx['background']
        validate_model(d['native'])
        if d["native"] == "WDeep" or (stage == "01-02" and d["native"] == "WVein" and z["id"] in (1, 2)):
            # EN_BG_CENTER's X-only mode keeps the one-screen room centered
            # over the course's source marker. Leave both pipe positions alone.
            markers = []
            for row in rows(b[7], 16, b'\xff'*4):
                actor, x, _, mode, zone = u(">3H2xIB", row)
                if actor == 436 and zone == z["id"] and mode == 0:
                    markers.append(x)
            if len(markers) != 1 or not z["x"] <= markers[0] - 248 <= z["x"] + z["w"] - 496:
                raise ValueError(f"Unexpected cave view marker for {stage}, zone {z['id']}")
            z.update(x=markers[0] - 248, w=496)
            if d["native"] == "WDeep":
                # Keep the source center at 5:3. The fixed rooms have a
                # spare row of rock at both ends. Leave vertical tracking
                # intact in the taller P-Switch vault.
                if z["h"] != 272:
                    raise ValueError(f"Unexpected fixed cave height in {stage}")
                z.update(y=z["y"] - 13, h=298)
        key=(d['native'],d['offsetY'],d['offsetX'],d['parallax'])
        if key not in indices:
            indices[key]=len(indices)
            backgrounds+=p('<Hhh2x16sB3x',indices[key],key[1],key[2],key[0].encode('ascii'),key[3])
        z.update(bg=indices[key],music=d['music'])
        audit.append(d)
        zdata+=p('<4H4xBB6xBBBxB3x',z['x'],z['y'],z['w'],z['h'],z['id'],z['bound'],
                 z['tracking'],z['progress'],z['music'],z['bg'])
    return bytes(zdata),bytes(backgrounds)

def audit(path,stats):
    fields=['stage','area','zone','sourceTheme','sourceA','sourceB','sourceMusic','sourceShade',
            'native','music','parallax','offsetX','offsetY','donor']
    with Path(path).open('w',newline='') as out:
        writer=csv.DictWriter(out,fieldnames=fields)
        writer.writeheader()
        counts=Counter()
        for s,areas in sorted(stats.items()):
            for i,area in sorted(areas.items()):
                for d in area['backgrounds']:
                    writer.writerow(dict(stage=s,area=i,**d))
                    counts[d['native']]+=1
    return counts
