"""Sample Peach's Castle from the W1 landmark model for its course glyph."""
def badge(out):
    import subprocess
    from pathlib import Path
    import sys
    sys.path.insert(0,str(Path(__file__).resolve().parent/'routes'))
    from mapchips.props import Sheet,Frames,Part
    from render import door_map,door_tint
    from maps import load
    from patches import rgba_png,crop,resize
    src=Sheet(0)
    name='cobPeachCastle'
    src.archive(name)
    root=src.models[name]
    key=(name,'door_env')
    place=next(p for g,n,p in load(name) if g.startswith('3D') and n==name)
    src.scene.tex[key]=door_map(src.scene.tex[key],door_tint(place))
    part=Part(root,None,src.indices)
    packet=Frames.draw(src,part,root,None,0,.39,0,13)
    raw=subprocess.check_output([str(Frames().exe),'256'],input=packet)
    # Scale the three roofs and pennant together, with a 1px HUD keyline.
    frame=crop(raw[:256*256*4],256,256,2)
    w,h=frame.w,frame.h
    v=min(28/w,28/h)
    W,H=round(w*v),round(h*v)
    source=resize(frame,W,H)
    dest=bytearray(4096)
    for y in range(H):
        for x in range(W):
            i=(y*W+x)*4
            j=((y+(32-H)//2)*32+x+(32-W)//2)*4
            r,g,b,a=source[i:i+4]
            if a<38:continue
            for at in (j-128,j-4,j+4,j+128,j+132):
                if not dest[at+3]:dest[at:at+4]=bytes((28,14,21,242))
    for y in range(H):
        for x in range(W):
            i=(y*W+x)*4
            j=((y+(32-H)//2)*32+x+(32-W)//2)*4
            r,g,b,a=source[i:i+4]
            if a<48:continue
            dest[j:j+4]=bytes((min(255,int(r*1.25)),min(255,int(g*1.17)),min(255,int(b*1.10)),255))
    out.write_bytes(rgba_png(32,32,dest))
if __name__=='__main__':
    from projection import OUT
    badge(OUT/'Peach.png')
