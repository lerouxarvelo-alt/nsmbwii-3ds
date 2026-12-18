"""Build the directional and eyelid poses of the World 1 map enemy."""
import sys
from pathlib import Path
from patches import rgba_png

def bake(dest):
    sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'action'))
    from action import Frames, SIZE, FOOT
    actor=Frames('kuribo')
    def sample(yaw,tick,eyelid=0):
        tex={'kuribo_eye.0':'kuribo_eye.'+str(eyelid)} if eyelid else None
        actor.frame(actor.pose('walk',tick,1.285,yaw,13,tex=tex),9)

    # Six display ticks per cel for the idle step. The player can approach
    # either side of the crossing or come down from the green house.
    for yaw in (0,85,180):
        for i in range(8):
            sample(yaw,7.5*i)
    for lid in (1,2):
        for t in (6,36):
            sample(0,t,lid)
    for yaw in (29,56,117,148):
        sample(yaw,0)
    atlas=bytearray(256*128*4)
    for i,raw in enumerate(actor.render(raw=True)):
        for k,a in enumerate(raw[3::4]):
            if a<5:continue
            x=k%SIZE-FOOT[0]+16
            y=k//SIZE-FOOT[1]+28
            if not (0<x<31 and 0<y<31):
                raise ValueError(f'Patrol cell {i} clips at {x},{y}')
            j=4*((i//8*32+y)*256+i%8*32+x)
            r,g,b=raw[4*k:4*k+3]
            # The overhead field light cools the crown. Preserve white eyes.
            if r>g+28 and g>b+12:
                r-=max(0,(r-162)*3//8)
                b+=min(13,(r-b)//6)
            atlas[j:j+4]=bytes((r,g,b,a))
    (dest/'Lookout.png').write_bytes(rgba_png(256,128,atlas))
    print('W1 guard: three walk directions, two eyelids, four turn poses')
