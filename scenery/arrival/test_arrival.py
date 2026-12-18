"""Check both complete source sheets, then exercise first-entry and skip behavior."""
from pathlib import Path
import subprocess
from arrival_art import CACHE, HERE
from host import compile_cpp
from verify import read_png


def verify():
    for key, width, count, w, h in (('Arrival',256,3,84,64), ('Larry',128,8,32,32)):
        rgba = read_png(CACHE/'out'/(key+'.png'),width,64,4)
        cells=[]
        for i in range(count):
            x,y=i%(width//w)*w,i//(width//w)*h
            data=b''.join(rgba[4*(j*width+x):4*(j*width+x+w)] for j in range(y,y+h))
            alpha=data[3::4]
            assert min(alpha)==0 and max(alpha)==255
            assert not any(alpha[:w]+alpha[-w:]+alpha[::w]+alpha[w-1::w])
            cells.append(data)
        assert len(set(cells))==count
    subprocess.run([str(compile_cpp(HERE/'ArrivalCheck.cpp', HERE/'Arrival.hpp'))],check=True)
    print('World 1 arrival poses and 766 skip/finish cases passed')


if __name__=='__main__':
    verify()
