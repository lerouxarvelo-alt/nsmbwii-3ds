"""Integration checks for the generated World 1 map and animated textures."""
from framework.map_cache import check_map


def packed(boxes,width,height,page):
    # Allocate at pixel granularity so a one-texel bleed counts as a failure.
    taken=[0]*height
    for x,y,w,h in boxes:
        assert w>0 and h>0 and 0<=x<=width-w and 0<=y<=height-h
        assert x//page==(x+w-1)//page
        span=((1<<w)-1)<<x
        for row in range(y,y+h):
            assert not taken[row]&span, (x,y,w,h)
            taken[row]|=span


def check(cache):
    plan={'grassland','map-motion','landscapes','route-events'}
    first=check_map(cache,plan)
    try:
        check_map(cache,plan-{'grassland'})
    except ValueError as e:
        assert '--prepared' in str(e)
    else:
        raise AssertionError('Accepted a scenery cache with a different format')
    assert (first['width'],first['height'])==(1024,256)
    r=cache/'scenery/routes'
    roads=first['roads']
    paths=roads['paths']
    assert len(paths)==18 and len(roads['stops'])==5 and len(roads['lit'])==7
    assert {(a,b) for a,b,*_ in paths}=={(1,1),(2,1),(3,1),(3,2),(22,1),(4,1),(5,1),(6,1)}
    # Only one route is animated by a separate geometry clip in this region.
    assert [track['stage'] for track in first['tracks']]==[5]
    beat=first['rhythm']
    rows=beat['rows']
    assert rows==84 and len(beat['timing'])==120
    drift=beat['drift']
    assert len(drift)==101 and drift[0]==drift[-1] and min(drift)<0<max(drift)
    assert len(set(drift))>40 and max(map(abs,drift))<=320
    clouds=beat['clouds']
    assert len(clouds)==15 and len({zoom for _,_,zoom,_,_ in clouds})>1
    # Sweep all camera centers at the widest possible view. Drift translates
    # these intervals together. Count a cloud at either inclusive edge.
    edges=[]
    for cx,cy,zoom,w,h in clouds:
        assert 0<zoom<=1024 and 0<w<=64 and 0<h<=32 and h/2<=cy/16<=128-h/2
        reach=(200+w/2)*1024/zoom
        edges.extend([(cx/16-reach,-1),(cx/16+reach,1)])
    current=peak=0
    for _,direction in sorted(edges):
        current-=direction
        peak=max(peak,current)
    assert current==0 and peak<=9
    groups=beat['groups']
    cells=beat['cells']
    assert beat['visible']==max(sum(x<v+416 and x+w>v for x,y,w,h,c,i in groups) for v in range(1024))
    sizes=[max(seq) for seq in zip(*beat['timing'])]
    assert sizes==[4,3] and min(map(min,beat['timing']))>=0
    assert beat['timing'][0]==beat['timing'][-1]
    poses=[]
    for x,y,w,h,c,i in groups:
        assert c in (0,1) and 0<=x<=1024-w and rows//2+1<=y<=256-h
        poses.extend(range(i,i+sizes[c]))
    assert sorted(poses)==list(range(len(cells)))
    packed(cells,2048,rows,1024)
    frame=(r/'Base1Land@2x.rgba').read_bytes()
    assert len(frame)==2048*512*4
    assert not any(frame[3:4*(rows+2)*2048:4])
    assert min(frame[4*256*2048+3::4])==255
    plants=(r/'Breeze.rgba').read_bytes()
    assert len(plants)==2048*rows*4
    for x,y,w,h in cells:
        assert any(any(plants[4*(2048*j+x)+3:4*(2048*j+x+w):4]) for j in range(y,y+h))
    gate=first['gates']
    assert gate['count']==9 and len(gate['boxes'])==18
    assert all((w*2,h*2)==(du,dv) for x,y,w,h,u,v,du,dv in gate['boxes'])
    plots=gate['plots']
    assert len(plots)==3
    for (x,y,w,h,u,v,du,dv),center in zip(plots,[315,389,604]):
        assert abs(x+w//2-center)<=3 and 75<y<105 and 28<=h<=42
        assert du>=w and dv>=h
    packed([box[4:] for box in gate['boxes']+plots],256,256,256)
    for name,n,end in [('enter',19,9),('leave',28,0)]:
        assert len(gate[name])==2
        for key in gate[name]:
            assert len(key)==n and key[0]==min(key)==0 and key[-1]==end and max(key)==9
    print(f'World 1 map: {len(paths)} paths, {len(groups)} groups, {len(cells)} poses, '
          f'{len(gate["boxes"])} door panels, {len(clouds)} clouds, gate and airship checksums verified',flush=True)
