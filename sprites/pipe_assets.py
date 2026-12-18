"""Stage the Wii pipe meshes and swap safe tile fallbacks for native solids."""
from collections import Counter
from hashlib import sha256
from pathlib import Path
from struct import pack, unpack_from
from typing import NamedTuple

if __package__:
    from .rider_assets import OBJECT, OUTPUT, load_wii, model_blob, save, w
else:
    from rider_assets import OBJECT, OUTPUT, load_wii, model_blob, save, w

import gold
import wii

SOURCE = "a032854f3d38d6b2cefde7a81e30ac156a784f19f75e7cd00ee677afc6ceb01b"
ROOMS = (("04-38", 1), ("07-01", 2), ("07-04", 1), ("09-04", 1))
NATIVE = 192
MARKER = 0xb1d0
STEM = ("WiiPipeTop", "WiiPipeTube")


def texture(color):
    """Decode the GX RGB565 tiles referenced by the source PAT0 palette."""
    p = w.idx["obj_dokan." + str(color)]
    assert w.get(p+28, "HHI") == (64, 64, 4)
    data = w.get(p + w.u(w.data, p+16), "4096H")

    def rgb(x, y):
        offset = ((y//4)*16+x//4)*16+(y%4)*4+x%4
        value = data[offset]
        return tuple(round(255*((value >> k) & mask)/mask)
                     for k, mask in ((11, 31), (5, 63), (0, 31)))

    return [[rgb(x, y) for x in range(64)] for y in range(64)]


def geometry():
    raw = (OBJECT / "obj_dokan.arc").read_bytes()
    if sha256(raw).hexdigest() != SOURCE:
        raise ValueError("Expected Wii USA revision 2 Object/obj_dokan.arc")
    data = load_wii(raw)["g3d/obj_dokan.brres"]
    w.load(data)
    models = {n:p for g,n,p in w.brres(data) if g.startswith("3DModels")}
    result = {}
    for piece, name in enumerate(("obj_dokan_A", "obj_dokan_B")):
        vertices, triangles = w.vertices(models[name], 0)
        assert (len(vertices),len(triangles)) == ((42,48),(14,12))[piece]
        # The origin of the cap is under its rim. The tube is centered.
        # Both parts run from 0 to -16 in the item transform.
        mesh = [((x, y-(8 if piece else 16), z), normal,
                 (max(.008,min(.992,u)),max(.008,v)),rgba)
                for _,(x,y,z),normal,rgba,(u,v) in vertices]
        faces = [(a,c,b) for a,b,c in triangles]
        for color in range(4):
            blob,_ = model_blob(mesh,faces,texture(color))
            result[STEM[piece]+str(color)] = blob
    return result


class Pipe(NamedTuple):
    stage: str
    x: int
    y: int
    zone: int
    down: bool
    first: int
    second: int
    speed: int
    color: int
    slot: int

    @property
    def anchor(self):
        return self.y if self.down else self.y + 16

    def fallback(self):
        h = min(self.first, self.second)
        top = self.y//16 if self.down else self.y//16+1-h
        return pack("<5H6x",75+2*self.color+self.down,self.x//16,top,2,h)

    def actor(self, index):
        # Move the maximum-length native solid into the floor/ceiling.
        # Its leading face always coincides with the pipe's outer lip.
        h = max(self.first, self.second)
        up = self.down == (self.first > self.second)
        top = self.anchor - (h-self.first if self.down else self.first)*16
        direction = 2 if up else 3
        d2 = abs(self.second-self.first)<<20 | (self.speed-1)<<16 | MARKER | (h-1)
        return pack("<HHHBBIIBBBB4x",NATIVE,self.x,top,0,0,
                    direction<<24,d2,self.zone,0,0,index+1)

    def descriptor(self):
        world, level = map(int,self.stage.split("-"))
        return (world<<8|level,self.x,self.anchor,self.first*16,self.second*16,
                self.speed,self.color,self.slot,int(self.down))


def placements():
    pipes = []
    limits = [0]*4
    for stage,area in ROOMS:
        key = f"course/course{area}.bin"
        parts = wii.blocks(load_wii(wii.STAGE/(stage+".arc"))[key])
        rows = sorted(wii.rows(parts[7],16,b"\xff"*4),key=lambda row:(row[12],unpack_from(">H",row,2)))
        # Reuse a prepared model only outside a full 640-pixel render span.
        last = {}
        for row in rows:
            t,x,y,d = unpack_from(">3H2xI",row)
            if t not in (339,353):
                continue
            color = (d>>16)&3
            z = row[12]
            xs = last.setdefault((z,color),[])
            slot = next((i for i,old in enumerate(xs) if x-old>=640),len(xs))
            if slot == len(xs):
                xs.append(x)
            xs[slot] = x
            limits[color] = max(limits[color],len(xs))
            pipes.append(Pipe(stage,x,y,z,t==353,2+(d&15),2+((d>>4)&15),
                              1+((d>>8)&15),color,slot))
    if Counter(p.stage for p in pipes) != dict(zip((s for s,_ in ROOMS),(10,6,60,4))):
        raise ValueError("Unexpected set of Wii moving pipes")
    return pipes, limits


def patch_course(data, stage, area, pipes):
    files = gold.load_gold(data)
    key = f"course/course{area}"
    parts = gold.blocks(files[key+".bin"])
    bg = list(wii.rows(files[key+"_bgdatL1.bin"],16,b"\xff\xff"))
    actors = list(wii.rows(parts[7],24,b"\xff"*4))
    for i, pipe in enumerate(pipes):
        if pipe.stage != stage:
            continue
        actor = pipe.actor(i)
        if actor in actors:
            if pipe.fallback() in bg:
                raise ValueError("Duplicate moving pipe in " + stage)
            continue
        if pipe.fallback() not in bg:
            raise ValueError("Missing fallback for " + repr(pipe))
        bg.remove(pipe.fallback())
        actors.append(actor)
    actors.sort(key=lambda row:(row[16],unpack_from("<H",row,2)[0]))
    parts[7] = b"".join(actors)+b"\xff"*4
    ids = {unpack_from("<H",row)[0] for row in wii.rows(parts[8],4)}
    parts[8] = b"".join(pack("<Hxx",k) for k in sorted(ids|{NATIVE}))
    files[key+".bin"] = gold.rebuild(parts)
    files[key+"_bgdatL1.bin"] = b"".join(bg)+b"\xff\xff"
    return gold.sarc(files)


def generate():
    blobs = geometry()
    pipes,limits = placements()
    OUTPUT.mkdir(parents=True,exist_ok=True)
    text = ["#pragma once",'#include "WiiPipe.hpp"', "namespace wii_pipe {",
            "constexpr Definition pipes[]={"]
    for pipe in pipes:
        text.append("{"+",".join(str(i) for i in pipe.descriptor())+"},")
    text += ["};","constexpr unsigned slotBases[]={"+
             ",".join(str(sum(limits[:i])) for i in range(4))+"};",
             f"constexpr unsigned slots={sum(limits)};",
             "constexpr ModelInfo models[][2]={"]
    for color in range(4):
        pairs = []
        for i, stem in enumerate(STEM):
            name = stem+str(color)
            pairs.append('{"%s","Item/%s",%d,%d}'%(name,name,len(blobs[name]),(42,14)[i]))
            save(OUTPUT/(name+".bcres"),blobs[name])
        text.append("{"+",".join(pairs)+"},")
    text += ["};","}",""]
    save(OUTPUT/"WiiPipeData.hpp","\n".join(text))
    print("Wii moving pipes",len(pipes),"models",sum(map(len,blobs.values())),"bytes, slots",limits)


def install(romfs, generated=OUTPUT):
    romfs = Path(romfs)
    pipes,_ = placements()
    updates = {}
    for stage, area in ROOMS:
        path = romfs/"Course"/("W"+stage+".sarc")
        updates[path] = patch_course(path.read_bytes(),stage,area,pipes)
    items = romfs/"Model/Item"
    items.mkdir(parents=True,exist_ok=True)
    for stem in STEM:
        for color in range(4):
            name = stem+str(color)+".bcres"
            updates[items/name] = (Path(generated)/name).read_bytes()
    for path, blob in updates.items():
        if not path.exists() or path.read_bytes()!=blob:
            path.write_bytes(blob)


if __name__ == "__main__":
    import sys
    if len(sys.argv)==2:
        install(sys.argv[1])
    else:
        generate()
