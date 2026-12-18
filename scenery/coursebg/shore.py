"""The dry sides of 1-4 use the two 0102 models with the horizon raised behind the arch."""
from struct import unpack_from,pack_into
import pasture,wgrass

def _arch(path,entry):
    data=bytearray(path.read_bytes())
    layers=wgrass.streams(data)
    _,buffers=pasture._buffers(data)
    near=[]
    for i in range(-1,5):
        x=56+i*369
        near.append((x-(20 if i<0 else 0),103,199,-77,194,254))
        near.append((x+129,101,215,-79,2,62))
    pasture._strip(data,layers[3],3,buffers[3],near)
    middle=[]
    for repeat in range(2):
        x=-232+760*repeat
        middle+=[(x,77,154,-46,107,148),(x+188,62,157,-46,151,191),(x+328,51,119,-46,65,105),(x+367,60,130,-46,107,148)]
    pasture._strip(data,layers[4],4,buffers[4],middle)
    for group,dy in ((0,32),(1,41),(5,13),(6,10),(7,16)):
        for p in layers[group]:
            y=unpack_from('<f',data,p+4)[0]
            pack_into('<f',data,p+4,y+dy)
    for p in layers[0]:
        u=unpack_from('<f',data,p+12)[0]
        pack_into('<f',data,p+12,.991*u+.004)
    path.write_bytes(data)
    return path

def build():
    return (_arch(pasture.render('WShore'),True),_arch(pasture.render('WIslet'),False))
