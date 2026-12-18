"""Read-only conversion audit. Run with python3 -B sprites/audit.py."""
import sys
sys.dont_write_bytecode=True
from pathlib import Path
from collections import Counter,defaultdict
from struct import unpack_from as u
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'course'))
import build,wii,tiles,sprites

def rooms():
    for st,a,b,l in wii.iter_areas():
        ctx=dict(zones=build.zones(b[9]),entrances=build.entrances(b[6]),stats={})
        names,native=tiles.convert(st,a,b,l,ctx)
        ctx.update(tilesets=names,native_layers=native)
        obj=sprites.Convert(st,a,b,l,ctx)
        recs=obj.run()
        yield st,a,b,ctx,obj,recs
if __name__=='__main__':
    counts=Counter()
    report=defaultdict(Counter)
    uncovered=defaultdict(Counter)
    linkerrors=[]
    stars=defaultdict(list)
    source=defaultdict(list)
    pathErrors=[]
    spine_events = set()
    for st,a,b,ctx,o,recs in rooms():
        report[st].update(o.unhandled)
        for t,n in o.unhandled.items():uncovered[t][st]+=n
        counts['areas']+=1
        counts['Wii sprites']+=len(o.entries)
        counts['Gold sprites']+=len(recs)
        counts['adapted']+=sum(o.adapted.values())
        counts['cosmetic']+=sum(o.decor.values())
        counts['omitted']+=sum(o.unhandled.values())
        counts['boss arena']+=sum(o.boss.values())
        counts['minigames']+=sum(o.side.values())
        for tt,_,_,_,_,d,_,_ in o.entries:
            if tt in (32,155,389):source[st].append((d>>8)&3)
        links={r[18] for r in recs if u('<H',r)[0] in (53,54,166,188)}
        if st == "08-07":
            groups = {r[18]: r for r in recs if u("<H", r)[0] == 188}
            assert len(groups) == sum(t == 297 for t, *_ in o.entries)
            for ident, controller in groups.items():
                path = (u("<I", controller, 8)[0] >> 20) & 15
                assert ident and path in o.pathids
                event = controller[6]
                assert 0 < event <= 64 and event not in spine_events
                spine_events.add(event)
                children = [r for r in recs if u("<H", r)[0] == 257 and r[18] == ident]
                assert sorted(r[12] for r in children) == [0, 1, 2]
                assert all(r[6] == event for r in children)
        for r in recs:
            t,x,y=u('<3H',r)
            assert len(r)==24 and t<326
            assert r[16] in o.zones
            if t in (59,60,100,101,203,204,249,250,257,259) and r[18] not in links:
                linkerrors.append((st,a,t,x,y,r[18]))
            if t in (290,291,320,152):
                n=(u('<I',r,8)[0]>>4)&255
                if n not in o.pathids:pathErrors.append((st,a,t,n))
            if t==219:stars[st].append((r[9]>>4)&3)
            if t==52 and r[10] not in o.ent:print('missing respawn',st,a,r[10])
            if t==22 and ((r[8]&15)|(r[10]&240)) not in o.ent:print('missing entrance',st,a)
    print('TOTAL',dict(counts))
    assert {st:sorted(l) for st,l in source.items()}=={st:sorted(l) for st,l in stars.items()}
    print('star groups',len(stars),'source alternate duplicates',[(st,v) for st,v in stars.items() if len(v)>3])
    print('broken path links',pathErrors[:12])
    assert not pathErrors and not linkerrors
    print('broken controller links',linkerrors[:12])
    print('W1 missing',[(st,dict(c)) for st,c in report.items() if c and st.startswith('01')])
    print('missing',[(t,sum(c.values())) for t,c in sorted(uncovered.items(),key=lambda p:-sum(p[1].values()))])
