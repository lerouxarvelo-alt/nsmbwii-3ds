"""Keep high detail scenery out of the fixed layout archive heap."""
import json,os,sys,subprocess
from pathlib import Path
from struct import pack

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'scenery'))
from host import CACHE,compile_cpp
from verify import read_png

def base(world):
    if world==6 and os.environ.get('TWIN_MAP_GROWTH')=='1':
        return CACHE/'growth/Base6'
    if world in (1,2,3,6,7,8) and os.environ.get('TWIN_ROUTE_EVENTS')=='1':
        return CACHE/'routes'/f'Base{world}'
    return CACHE/'out'/f'W{world}'

def geometry(w,h):
    return min(1024,1<<(w-1).bit_length()),min(1024,1<<(h-1).bit_length())

def rgba(src):
    n=len(src)//3
    out=bytearray(4*n)
    for j in range(3):out[j::4]=src[j::3]
    out[3::4]=b'\xff'*n
    return out

def compile_one(world,dest,encoder):
    source=base(world)
    desc=json.loads((CACHE/'out'/f'W{world}.json').read_text())
    w,h=desc['width']*2,desc['height']*2
    alpha=world==1 and os.environ.get('TWIN_GRASSLAND')=='1'
    if alpha:
        frame=bytearray(source.with_name(source.name+'Land@2x.rgba').read_bytes())
        if len(frame)!=4*w*h:raise ValueError('Missing island silhouette')
        if min(frame[128*2*w*4+3::4])!=255:raise ValueError('Sky peeks through under the map')
        # These rows are above even the tallest silhouette. Store the motion
        # poses here so all the map art still uses exactly two GPU pages.
        info=json.loads((source.parent/'routes.json').read_text())['worlds']['1']['rhythm']
        band=(source.parent/'Breeze.rgba').read_bytes()
        rows=info['rows']
        if rows!=84 or len(band)!=rows*w*4 or any(frame[3:(rows+2)*w*4:4]):
            raise ValueError('The motion atlas intersects visible terrain')
        frame[:len(band)]=band
    else:
        frame=rgba(read_png(source.with_name(source.name+'@2x.png'),w,h))
    tw,th=geometry(w,h)
    parts=[]
    for by in range(0,h,th):
        for bx in range(0,w,tw):
            span=min(w-bx,tw)
            raw=bytearray()
            for j in range(by,by+th):
                offset=(min(h-1,j)*w+bx)*4
                raw+=frame[offset:offset+span*4]
                if span<tw:raw+=raw[-4:]*(tw-span)
            data=subprocess.run([str(encoder),str(tw),str(th),str(int(alpha))],input=raw,stdout=subprocess.PIPE,check=True).stdout
            if len(data)!=tw*th//(1 if alpha else 2):raise ValueError('Incomplete tiled texture')
            parts.append(data)
    if not 1<=len(parts)<=2:raise ValueError('Map exceeds 1 MiB')
    blob=pack('<8I',0x474c5754,3 if alpha else 1,world,w,h,tw,th,len(parts))+b''.join(parts)
    path=dest/f'W{world}.bin'
    path.write_bytes(blob)
    print(path.name,w,h,len(blob)-32,'bytes')

if __name__=='__main__':
    dest=CACHE/'landscape'
    dest.mkdir(parents=True,exist_ok=True)
    encoder=compile_cpp(ROOT/'select/encode.cpp',ROOT/'tiles/bake.cpp')
    for world in range(1,10):compile_one(world,dest,encoder)
