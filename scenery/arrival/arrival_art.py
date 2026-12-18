"""Sample the World 1 opening from the campaign's own object and map archives."""
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from mapchips.props import CACHE, Frames, Part, Sheet, mesh, motion, png


def bake(directory):
    frames = Frames()
    directory.mkdir(parents=True,exist_ok=True)

    def render(name, dest, width, cells):
        sheet = bytearray(width*64*4)
        archive = Sheet(0)
        archive.archive(name)
        model = archive.models[name]
        part = Part(model, None, archive.indices)
        for (rect, clip, t, yaw, pitch, zoom, cx, cy) in cells:
            x,y,w,h = rect
            pose = motion.Clip(mesh.data[archive.tracks[clip]:], player=False)
            packet = frames.draw(archive, part, model, pose, t, zoom, yaw, pitch)
            raw = subprocess.check_output([str(frames.exe), '256'], input=packet)
            if len(raw)!=256*256*4*5:
                raise ValueError('Incomplete opening pose')
            # Evaluate in the same key light as the rest of the region.
            # Restore the fill contribution on the shaded side of the hull.
            for j in range(256):
                line = raw[j*1024:(j+1)*1024]
                if not max(line[3::4]):
                    continue
                for i, alpha in enumerate(line[3::4]):
                    if alpha<=3:
                        continue
                    dx,dy = i-128+cx,j-128+cy
                    if not (0<dx<w-1 and 0<dy<h-1):
                        raise ValueError(f'{name} {clip} {t} clips at {(dx,dy)}')
                    off = 4*((dy+y)*width+x+dx)
                    for k, c in enumerate(line[i*4:i*4+3]):
                        sheet[off+k] = min(255,(c*(328 if width==256 else 364)+128)//256+6)
                    sheet[off+3] = alpha
        (directory/dest).write_bytes(png(width,64,sheet))

    # Sample the mast rotation and bob from the map ship. Store the smaller
    # Larry poses separately in RGBA4 to preserve blue hair and face details.
    render('cobKoopaShip','Arrival.png',256, [((84*i,0,84,64),
            'cobKoopaShip',5*i,87,19,.346,36,45) for i in range(3)])
    # Each cell is foot-registered, including the crouch on landing.
    poses = [('jumpA',2,65),('jumpA',15,76),('jumpA',25,73),
             ('jump_ed',3,38),('jump_ed',11,10),
             ('wait',0,0),('wait',17,0),('wait',33,0)]
    render('larry','Larry.png',128, [((32*(i%4),32*(i//4),32,32),
            clip,t,yaw,14,.55,16,28) for i,(clip,t,yaw) in enumerate(poses)])



if __name__=='__main__':
    bake(CACHE/'out')
