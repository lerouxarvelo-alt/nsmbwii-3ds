"""W1's mesh routes and course stop materials, sampled from the local disc.

The road meshes are always present in CS_W1. The game sweeps a texMask over
each mesh only once its exit has been earned. Keep the uncut scenery on the
map page and draw independently cropped meshes for the matching save bits.
"""
import os
from pathlib import Path
import subprocess

from patches import Patch, crop, delta, pack, rgba_png

GATES = {
    'mtRW101W102a': (1,1),
    'mtRW102W103a': (2,1), 'mtRW102W103b': (2,1),
    'mtRW103W1T0a': (3,1),
    'mtRW103W1W0a': (3,2),
    'mtRW1T0W104a': (22,1), 'mtRW1T0W104b': (22,1),
    'mtRW104Fb00a': (4,1), 'mtKuribo': (4,1),
    'mtKuriboBrown': (4,1), 'mtKuriboGray': (4,1),
    'mtRW105W1C0a': (5,1),
    'mtRW106W1C0a': (6,1),
}

def marker_images():
    if os.environ.get('TWIN_GRASSLAND')=='1':
        from sockets import materials
        yield from materials()
        return
    from mapchips.props import course_tints, marker_tex, Frames, Sheet, Part
    colors = course_tints()
    frames = Frames()
    for index, tint in enumerate(((3,4,11), colors['cobCourseOpen'],
                                  colors['cobCourseClear'], None, (7,215,94))):
        model_name = 'cobStart' if tint is None else 'cobCourse'
        src = Sheet(0)
        src.archive(model_name)
        model = src.models[model_name]
        if tint is not None:
            key = (model_name,'CO_CourseColor')
            src.scene.tex[key] = marker_tex(src.scene.tex[key],tint)
        part = Part(model,None,src.indices)
        stream = Frames.draw(src,part,model,None,0,.82,0,31)
        image = subprocess.check_output([str(frames.exe),'256'],input=stream)
        yield crop(image[:256*256*4],256,256,2)


def sample():
    from sample import RouteScene, raster, CAMERAS
    cam = CAMERAS[1]
    def image(gate):
        scene = RouteScene(1, {'RW105W1C0':0})
        scene.open_road = gate
        raw = subprocess.check_output([str(raster()), str(scene.run())])
        return raw[3*cam.width*cam.height:]
    base = image(None)
    for gate in dict.fromkeys(GATES.values()):
        patch = delta(base,image(gate),cam.width*2,cam.height*2)
        if not patch:
            raise ValueError('Unrendered W1 road at '+str(gate))
        yield gate,patch

# Each cut corresponds to a physical fork or bridge. Crop from the direction
# Mario walks, using the same 54 update reveal window as the path glints.
# Coordinates are on the 2x landscape sample grid.
EAST, NORTH, SOUTH, WEST = range(4)
PARTS = {
    (1,1): ((0,0,2048,512,EAST,0,54),),
    (2,1): ((0,0,2048,324,NORTH,0,54),(0,324,2048,512,EAST,0,54)),
    (3,1): ((0,0,798,324,NORTH,0,54),(0,324,798,512,EAST,0,9),
            (798,0,2048,512,EAST,9,54)),
    (3,2): ((0,0,794,512,SOUTH,0,26),(794,0,2048,512,EAST,26,54)),
    (22,1): ((0,0,1096,512,EAST,0,29),(1096,0,2048,512,EAST,29,54)),
    (4,1): ((0,0,1320,302,WEST,30,54),(0,302,1320,512,EAST,0,19),
            (1320,260,1526,512,EAST,19,41),(1526,260,2048,512,EAST,41,54),
            (1320,0,2048,260,NORTH,41,54)),
    (5,1): ((0,0,2048,512,EAST,38,54),),
    (6,1): ((0,0,1748,512,EAST,0,36),(1748,0,2048,512,NORTH,36,54)),
}
WIDTH,HEIGHT = 512,128


def pieces(patch, parts):
    """Keep map-space and texel boundaries coincident after 2x reduction."""
    total = 0
    for left,top,right,bottom,axis,start,end in parts:
        x = max(patch.x,left)
        y = max(patch.y,top)
        r = min(patch.x+patch.w,right)
        b = min(patch.y+patch.h,bottom)
        if x>=r or y>=b:
            raise ValueError('Road split missed the source mesh')
        stride = patch.w*4
        pixels = b''.join(patch.rgba[(j-patch.y)*stride+(x-patch.x)*4:
                                      (j-patch.y)*stride+(r-patch.x)*4] for j in range(y,b))
        sub = crop(pixels,r-x,b-y)
        if not sub:
            raise ValueError('Empty road split')
        x += sub.x
        y += sub.y
        w,h = (sub.w+(x&1)+1)&~1, (sub.h+(y&1)+1)&~1
        out = bytearray(w*h*4)
        for j in range(sub.h):
            dst = ((j+(y&1))*w+(x&1))*4
            out[dst:dst+sub.w*4] = sub.rgba[j*sub.w*4:(j+1)*sub.w*4]
        total += sum(out[3::4])
        yield Patch(x&~1,y&~1,w,h,bytes(out)),axis,start,end
    if total != sum(patch.rgba[3::4]):
        raise ValueError('Road split lost or duplicated pixels')


def bake(dest, samples=sample):
    from projection import meta
    spots = list(marker_images())
    tiles = {i:p for i,p in enumerate(spots)}
    records = []
    for gate, patch in samples():
        for sub,axis,start,end in pieces(patch,PARTS[gate]):
            index = len(tiles)
            tiles[index] = sub
            records.append([*gate,axis,start,end,sub.x//2,sub.y//2,sub.w//2,sub.h//2])
    placements,pixels,scale,_ = pack(WIDTH,HEIGHT,tiles,set(range(len(spots))))
    if scale<.5:
        raise ValueError('Road atlas resolution below native')
    for i,row in enumerate(records,len(spots)):
        row.extend(placements[i])
    (dest/'W1Roads.png').write_bytes(rgba_png(WIDTH,HEIGHT,pixels))
    print('W1 source paths:',len(records),'pieces at',round(2*scale,2),'x')
    detail=dict(paths=records,stops=[placements[i] for i in range(5)],
                peach=meta(1)['points']['W1X0'])
    if len(spots)>5:
        detail['peach'][0]+=7
        detail['lit']=[placements[i] for i in range(5,len(spots))]
    return detail
