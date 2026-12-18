"""Bake the moving light overlay from the camera's visibility masks."""
from pathlib import Path
from struct import pack
import json,subprocess,sys
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/'landscapes'))
from detail import base,CACHE,compile_cpp

def render(region,program,out):
    stem=base(region)
    def mask(tag):
        return stem.with_name(stem.name+tag).read_bytes()
    meta=json.loads((CACHE/'out'/f'W{region}.json').read_text())
    w,h=meta['width']//2,meta['height']//2
    materials=mask('Motion@2x.rgba')
    distance=mask('Far@2x.r8')
    if len(materials)!=w*h*64 or len(distance)!=w*h*16:
        raise ValueError(f'Projection dimensions changed for world {region}')
    cells=subprocess.run([str(program),str(region),str(w),str(h)],input=materials+distance,stdout=subprocess.PIPE,check=True).stdout
    if len(cells)!=4*w*h or any(i>5 for i in cells[::4]):raise ValueError('Invalid motion map')
    payload=pack('<8I',0x464c5754,1,region,w,h,4,0,0)+cells
    (out/f'R{region}.bin').write_bytes(payload)
    print('World',region,len(payload),'bytes',*[cells[::4].count(k) for k in range(1,6)])

def main():
    out=CACHE/'surface'
    out.mkdir(parents=True,exist_ok=True)
    compiler=compile_cpp(HERE/'flow.cpp')
    for i in range(1,10):render(i,compiler,out)
if __name__=='__main__':main()
