"""Test the private movie inputs, preview determinism and finalized packets."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from film import (
    DEST, HERE, SCENES, commands, compile_cpp, compile_film, effect_file,
    export, particle_cues, SRC, opened, model, opening_visible, opening_material,
    TEXTURED, FACE, GRADIENT, CREAM, ICING, eye_vertices, patterns
)


def cues(folder, opening_only=False):
    for _, path, length, shots, _, _ in ([SCENES['Opening']] if opening_only else SCENES.values()):
        rows = commands(path)
        parsed = particle_cues(rows)
        assert [x for x in parsed if x[1] != 4] == [x for x in rows if x[1] != 4]
        assert sum(r[1] == 1 for r in parsed) == shots
        assert all(0 <= x[0] < length for x in parsed)
        assert particle_cues(rows, folder / 'empty' / 'MovieDemo') == rows
    if effect_file('breff'):
        fx = [x for x in particle_cues(commands()) if x[1] == 4 and x[2] >= 100]
        assert [x[0] for x in fx] == [102, 157, 222, 302, 322, 342]
        assert [x[2] for x in fx] == [100, 101, 100, 102, 103, 100]
        assert [x[3] for x in fx] == [0, 105, 40, 60, 160, -40]
        assert all(x[5] == -400 and x[7] == 60 for x in fx)
    root = folder / 'lookup'
    for name in ('Effect', 'MovieDemo'):
        (root / name).mkdir(parents=True)
        for ext in ('breft', 'breff'):
            p = root / name / ('effect_wnmario_demo.' + ext)
            p.touch()
            assert effect_file(ext, root / 'MovieDemo') == p


def region(rgb, box, predicate):
    x0, y0, x1, y1 = box
    return sum(predicate(*rgb[j:j+3]) for y in range(y0, y1)
               for j in range(3*(400*y+x0), 3*(400*y+x1), 3))


def eye_poses():
    """Check the half-face transform and PAT0 timing on the opening movie rigs."""
    for rig,tag,closed,normal in (('MB','mr',543,551),('LB','lg',556,564),('KBB','kb',0,0)):
        data,entries=opened(SRC/(rig+'.arc'))
        info=model.Model(next(p for _,n,p in entries if n==rig and data[p:p+4]==b'MDL0'))
        mat,poly=next((i,j) for i,j,_,_ in info.calls() if info.material(i)[0]=='mat_player_eye')
        texture,ws,wt=info.material(mat)[1][0]
        assert texture==tag+'_player_eye.0'
        src=info.shape(poly)[0]
        dst=eye_vertices(data,info.group[8][mat][1],src,ws,wt)
        if rig=='KBB':
            assert src==dst, 'The Toad already uses the full width of the texture'
            continue
        assert ws==2 and min(v[4][0] for v in dst)<.1 and max(v[4][0] for v in dst)>1.9
        for a,b in zip(src,dst):
            assert a[:4]==b[:4] and a[5]==b[5]
            assert b[4]==(a[4][0]*2,a[4][1])
        table=next(p for _,n,p in entries if n=='000_010'+rig and data[p:p+4]==b'PAT0')
        keys=dict(patterns(data,table)['mat_player_eye'])
        assert keys[closed]==tag+'_player_eye.2' and keys[normal]==texture


def opening_cast():
    """Exercise the original visibility nodes, not only the final pixels."""
    for name in ('MB','LB','koopaJr','Cake','PresentBox_other'):
        data,resources=opened(SRC/(name+'.arc'))
        info=model.Model(next(p for _,tag,p in resources if tag==name and data[p:p+4]==b'MDL0'))
        visible=[]
        hidden=[]
        modes={}
        for mat,poly,anchor,_ in info.calls():
            label,_=info.material(mat)
            if not opening_visible(data,info,mat,anchor):
                hidden.append((label,anchor))
                continue
            visible.append(label)
            modes[label]=opening_material(data,info.group[8][mat][1],label,name)[0]
        if name in ('MB','LB'):
            assert 'mat_player_hair' not in visible and 'mat_player_hat' in visible
            assert modes['mat_player_face']&FACE and modes['mat_player_eye']&TEXTURED
        if name=='koopaJr':
            assert hidden==[('mat_bodyA',2)] and visible.count('mat_bodyA')==2
        if name=='Cake':
            assert modes['Cream_mt']&CREAM and modes['Cream_parts_mt']&ICING
        if name=='PresentBox_other':
            assert modes['mat_iceflower']&GRADIENT and modes['mat_fireflower']&GRADIENT


def previews(folder, opening_only=False):
    exe = compile_film()
    cases = {
        'Opening': (112, 490, 532, 548, 552, 558, 564, 1100, 1374, 2256, 2666, 2826, 3100),
        'Ending': (560, 1140, 2110, 3320),
        'Epilogue': (0, 410, 1370, 1500, 1554, 1556)
    }
    opening_cast()
    eye_poses()
    for story, ticks in cases.items():
        if opening_only and story!='Opening':continue
        stage = folder / (story + '.stage')
        export(stage, story)
        def take(order):
            subprocess.run([str(exe), str(stage), str(folder), *map(str, order)], check=True)
            out = {}
            for tick in ticks:
                raw = (folder / f'shot{tick}.ppm').read_bytes().split(b'255\n', 1)[1]
                assert len(raw) == 400*240*3
                out[tick] = raw
            return out
        rgb = take(ticks)
        assert rgb == take(reversed(ticks)), 'Pose or facial state leaked across previews'
        if story == 'Opening':
            # During the turn Luigi faces the viewer. Both irises must be
            # present with a clear gap above the nose. Mario blinks first.
            def blue(r,g,b):
                return b>r+38 and b>g+16 and r<125
            assert region(rgb[548],(222,167,225,170),blue)>=2
            assert region(rgb[548],(227,167,230,170),blue)>=2
            assert region(rgb[548],(225,167,227,170),blue)==0
            # Mario faces front as he gets back up after the cake lands.
            assert region(rgb[1374],(289,192,292,196),blue)>=2
            assert region(rgb[1374],(294,192,297,196),blue)>=2
            assert region(rgb[1374],(292,192,294,196),blue)==0
            for t,box,is_open in (
                    (532,(299,171,305,178),True),
                    (548,(295,169,303,175),False),
                    (552,(295,169,303,175),True),
                    (558,(219,166,229,172),False),
                    (564,(219,166,229,172),True)):
                n=region(rgb[t],box,blue)
                assert n>=2 if is_open else n==0, (t,n)
            # Check the two presents separately, without including the gold
            # trim on the red carpet. The restored shadow darkens the undersides.
            assert region(rgb[490], (73, 135, 167, 211),
                          lambda r, g, b: r > 214 and b < 105 and g > 90) > 1300
            assert region(rgb[490], (10, 155, 81, 210),
                          lambda r, g, b: b > 145 and b > r+60 and g>100) > 950
            # After the ship cut, flowers and planters return on opposite sides.
            assert region(rgb[2256],(0,118,45,171),
                          lambda r,g,b:r>210 and (r-g>95 or g-b>79))>320
            assert region(rgb[2256],(326,176,391,210),
                          lambda r,g,b:g>r+10 and g>b+40)>600
        elif story == 'Ending':
            # A floating crest alone leaves the sky visible through the air bag.
            assert region(rgb[1140], (130, 10, 170, 80),
                          lambda r, g, b: b > 216 and r < 129 and g > 125) < 1400
        else:
            # The shell keeps the root scale when a child cancels joint scale.
            assert region(rgb[1370], (255, 100, 396, 194),
                          lambda r, g, b: 2*g > 3*r and g > 1.3*b) > 1600
            assert max(rgb[1554]) == 255 and not any(rgb[1556])
        stage.unlink()


def streams(folder, opening_only=False):
    names=['Opening'] if opening_only else SCENES
    exe = compile_cpp(HERE / 'check_stream.cpp', HERE / 'MovieStream.hpp')
    subprocess.run([str(exe), *(str(folder / (s + '.bin')) for s in names)], check=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--streams', type=Path, help='Validate a folder with all three encoded reels')
    parser.add_argument('--streams-only', action='store_true')
    parser.add_argument('--opening-only',action='store_true',help='Check just the starting reel and its cast')
    args = parser.parse_args()
    if not args.streams_only:
        DEST.mkdir(parents=True, exist_ok=True)
        with TemporaryDirectory(dir=DEST) as tmp:
            cues(Path(tmp),args.opening_only)
            previews(Path(tmp),args.opening_only)
    if args.streams or args.streams_only:
        streams(args.streams or DEST,args.opening_only)
    print('Cinema checks passed')
