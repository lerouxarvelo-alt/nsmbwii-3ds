"""Emit switch state variants without moving either route's coin or entrance IDs."""
from collections import Counter
from struct import pack as p, unpack_from as u
from wii import rows
from gold import names
import tiles

STAGES={'03-04','03-05'}

def apply(stage,area,b,layers,ctx,active):
    if stage not in STAGES:return
    changes=Counter()
    theme=names(b[0])[1]
    custom=getattr(tiles.tilepacks,'switch_id',None)
    for i,source in layers.items():
        objects=Counter(u('>4H',r,2) for r in rows(source[:-2],10) if u('>H',r)[0]==57)
        if not objects:continue
        dst=bytearray()
        for r in rows(ctx['native_layers'][i][:-2],16):
            obj,xx,yy,w,h=u('<5H',r)
            k=xx,yy,w,h
            if obj!=55 or not objects[k]:
                dst+=r
                continue
            objects[k]-=1
            changes['rows']+=1
            changes['tiles']+=w*h
            if custom is not None:
                block=custom(theme,active)
                dst+=p('<H',block)+r[2:]
            elif active:
                dst+=p('<H',53)+r[2:]
        if any(objects.values()):raise ValueError(f'Unconverted switch row in {stage} area {area}')
        ctx['native_layers'][i]=bytes(dst)+b'\xff\xff'
    ctx['stats']['switch']=dict(active=active,art=custom is not None,**changes)
