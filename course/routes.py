"""Inspect native entrance graphs and lay out Gold progress paths along actual room links."""
from struct import pack as p,unpack_from as u,pack_into as put
from pathlib import Path
from collections import defaultdict,deque
import wii,gold,boss
from wii import rows

FF=b'\xff'*4
def read(pack):
    return {i:gold.blocks(pack[f'course/course{i}.bin']) for i in wii.areas(pack)}
def is_main(stage):
    return int(stage[3:]) in {*range(1,9),21,22,24,38}

def graph(areas):
    zones={(i,r[12]):r for i,b in areas.items() for r in rows(b[9],28)}
    exits={(i,r[8]):r for i,b in areas.items() for r in rows(b[6],24)}
    start=exits[1,areas[1][1][16]]
    graph=defaultdict(list)
    objects=defaultdict(list)
    errors=[]
    for (i,ident),r in exits.items():
        zone=(i,r[13])
        to=(r[9] or i,r[10])
        if zone not in zones:errors.append(('exit-zone',i,ident,r[13]))
        if r[16]&0x90:continue
        if to not in exits:
            errors.append(('broken-exit',i,ident,r[11],to))
            continue
        dest=exits[to]
        goal=(to[0],dest[13])
        if zone==goal:continue
        graph[zone].append((goal,r,dest))
    for i,b in areas.items():
        for r in rows(b[7],24,FF):
            zone=(i,r[16])
            if zone not in zones:errors.append(('actor-zone',i,u('<H',r)[0],r[16]))
            objects[zone].append(r)
            if u('<H',r)[0]==52 and (i,r[10]) not in exits:errors.append(('bad-checkpoint',i,r[10]))
    first=(1,start[13])
    queue=deque([first])
    prev={first:(None,None,start)}
    while queue:
        v=queue.popleft()
        for target,e,dest in graph[v]:
            if target in prev:continue
            queue.append(target)
            prev[target]=(v,e,dest)
    return zones,exits,objects,prev,errors

def review(stage,areas):
    zs,es,objs,prev,errors=graph(areas)
    goals=[];coins=[];mids=[];unseen=[]
    # The two block actors share Gold's generated mesh storage. Count distinct
    # dimensions once for each type, ignoring pivot, travel and timing fields.
    # In 7-1 Gold stalls on the course card at 19 combinations but loads at 18.
    for area, parts in areas.items():
        meshes = set()
        for row in rows(parts[7], 24, FF):
            kind = u("<H", row)[0]
            if kind in (192, 250):
                meshes.add((kind, row[12] & 15, row[13] & 15))
        if len(meshes) > 18:
            errors.append(("too-many-block-shapes", area, len(meshes)))
    for zone,r in zs.items():
        if zone not in prev:unseen.append(zone)
        if stage in ("02-22", "02-24") and any(u("<H", obj)[0] == 211 for obj in objs[zone]):
            walls = sorted((obj[8] & 1, u("<H", obj, 2)[0]) for obj in objs[zone]
                           if u("<H", obj)[0] == 212)
            expected = [(0, 1072), (1, 704)] if stage == "02-22" else [(0, 1040), (1, 736)]
            if walls != expected:
                errors.append(("roy-walls", zone, walls))
        if (stage in boss.EXCLUSIVES and zone == (2, 0)
                and areas[2][10] == boss.exclusive_marker(stage)):
            if r[:8] != areas[2][10][:8] or areas[2][7] != FF:
                errors.append(('invalid-custom-arena', zone))
            goals.append((zone, 'exclusive'))
            if zone not in prev:errors.append(('unreachable-goal',zone,'exclusive'))
        for obj in objs[zone]:
            t=u('<H',obj)[0]
            if t in (97,30,260,261,262,263,264,265,130):
                goals.append((zone,t))
                if zone not in prev:errors.append(('unreachable-goal',zone,t))
            if t==219:
                coins.append(obj[9]>>4)
                if zone not in prev:errors.append(('unreachable-coin',zone,obj[9]>>4))
                x, y = u("<2H", obj, 2)
                left, top, width, height = u("<4H", r)
                if is_main(stage) and not (left <= x <= left + width - 32 and top <= y <= top + height - 32):
                    errors.append(("coin-outside-camera", zone, obj[9] >> 4, x, y))
            if t==52:
                mids.append((zone,obj[10]))
                if zone not in prev:errors.append(('unreachable-midpoint',zone,obj[10]))
    if is_main(stage):
        if set(coins)!={0,1,2}:errors.append(('coin-count',coins))
        if not goals:errors.append(('no-goal',))
    return dict(stage=stage,areas=len(areas),zones=len(zs),reachable=len(prev),isolated=unseen,coins=coins,
                goals=goals,midpoints=mids,errors=errors)

def lay_out(stage,files,stats,active=False):
    """Use a single continuous numbering across areas, including vertical towers."""
    if not is_main(stage) and not stage.endswith('-20'):return
    areas=read(files)
    zones,entrances,objects,prev,errors=graph(areas)
    if errors:raise ValueError((stage,errors))
    # Prefer the boss exit over the secret pole in a tower.
    destinations=[]
    for (i,ident),e in entrances.items():
        if e[16]&0x90:continue
        if e[11]==15 or (stage.endswith('-38') and e[9]==2):
            destinations.append((0,(i,e[13]),u('<HH',e)))
    red=(stage=='03-04' and not active) or (stage=='03-05' and active)
    for zone,actors in objects.items():
        for a in actors:
            if u('<H',a)[0]!=97:continue
            secret=bool(a[11]&16)
            x,y=u('<2H',a,2)
            destinations.append((1 if secret==red else 2,zone,(x,y+144)))
    if not destinations:return
    _,zone,finish=min(t for t in destinations if t[1]in prev)
    chain=[]
    while zone is not None:
        parent,outgoing,arrival=prev[zone]
        x,y=u('<HH',arrival)
        gx,gy=finish
        zx,zy,w,h=u('<4H',zones[zone])
        # Gold treats x,y as path node coordinates rather than sprite origins.
        ax,ay,bx,by=[v+16 for v in (x,y,gx,gy)]
        ax,bx=(max(zx,min(t,zx+w-1))for t in (ax,bx))
        ay,by=(max(zy,min(t,zy+h-1))for t in (ay,by))
        if abs(bx-ax)>2*abs(by-ay):by=ay
        if abs(by-ay)>2*abs(bx-ax):bx=ax
        span=abs(ax-bx)+abs(ay-by)
        if span>=32:chain.append((zone,(ax,ay,bx,by),span))
        zone=parent
        if outgoing is not None:finish=u('<HH',outgoing)
    # The native campaign uses consecutive path numbers 1..5. Keep the
    # longest sections if a branching course has many single-screen transfers.
    chain.reverse()
    while len(chain)>5:chain.remove(min(chain,key=lambda row:row[2]))
    numbered={z:(j+1,xy)for j,(z,xy,_) in enumerate(chain)}
    for i,b in areas.items():
        if stats[i].get('nativeBattle'):
            if b[15] and stage=='08-24':
                pp=bytearray(b[15]);put('<H',pp,0,min(5,1+len(numbered)))
                b[15]=bytes(pp)
                files[f'course/course{i}.bin']=gold.rebuild(b)
            continue
        zdata=bytearray()
        paths=bytearray();nodes=bytearray()
        for z in rows(b[9],28):
            new=bytearray(z)
            key=(i,z[12])
            new[21]=numbered.get(key,(0,None))[0]
            zdata+=new
        for (area,zoneid),(ident,xy) in numbered.items():
            if area!=i:continue
            paths+=p('<3H6x',ident,len(nodes)//20,2)
            nodes+=p('<HH16xHH16x',*xy)
        b[9]=bytes(zdata);b[15]=bytes(paths);b[16]=bytes(nodes)
        files[f'course/course{i}.bin']=gold.rebuild(b)

def summarize(stage,files,stats):
    areas=read(files)
    review_result=review(stage,areas)
    if review_result['errors']:raise ValueError((stage,review_result['errors']))
    for i,b in areas.items():
        label=f'course/course{i}'
        # Always audit the actual final native data, including transplanted
        # encounters, hardware-only controllers, bonus rooms and extra paths.
        stats[i]['spriteCount']=len(b[7])//24
        stats[i]['zones']=[dict(zip(('x','y','w','h'),u('<4H',r)),id=r[12],bound=r[13],
                           music=r[22],tracking=r[20],bg=r[24],progress=r[21])for r in rows(b[9],28)]
        stats[i]['entrances']=[dict(zip(('x','y','cx','cy'),u('<2H2h',r)),
                              id=r[8],destarea=r[9],destid=r[10],type=r[11],zone=r[13],
                              flags=u('<H',r,16)[0],layer=r[14],order=r[20])for r in rows(b[6],24)]
        stats[i]['nativeSets']=gold.names(b[0])
        stats[i]['nativeProgress']=[dict(id=u('<H',r)[0],first=u('<H',r,2)[0],count=u('<H',r,4)[0])
                                     for r in rows(b[15],12)]
        stats[i]['isolatedZones']=[z for a,z in review_result['isolated']if a==i]
        actors=rows(b[7],24,FF)
        wanted=set(u('<H',r)[0]for r in actors)
        loaded=set(u('<H',r)[0]for r in rows(b[8],4))
        if wanted-loaded:raise ValueError((stage,i,'missing actor resources',wanted-loaded))
        for idx in (13,15):
            if len(b[idx+1])%20:raise ValueError((stage,i,'unaligned path'))
            for path in rows(b[idx],12):
                beg,n=u('<2H',path,2)
                if (beg+n)*20>len(b[idx+1]):raise ValueError((stage,i,'path bounds'))
        boundids={u('<H',r,16)[0]for r in rows(b[2],28)}
        backgrounds={u('<H',r)[0]for r in rows(b[4],28)}
        for z in rows(b[9],28):
            if z[13]not in boundids or z[24]not in backgrounds:raise ValueError((stage,i,'zone metadata'))
        if not b[6] or not b[9]:raise ValueError((stage,i,'missing entrance or zone'))
        for k in range(3):
            key=f'{label}_bgdatL{k}.bin'
            if key in files:rows(files[key],16,b'\xff\xff')
