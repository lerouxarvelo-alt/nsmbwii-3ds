"""Generate native Gold item meshes and motion tables for the green houses."""
from math import pi,sin,cos
from rider_assets import motion,model_blob,save,Rig,compact
from rails import generate

def rig(w,model):
    skeleton=Rig.__new__(Rig)
    skeleton.joints=[]
    for name,p in w.groups(model,1).items():
        j=w.u(w.data,p+16)
        q=w.s(w.data,p+92)
        parent=w.u(w.data,p+q+16) if q else None
        skeleton.joints.append((name,j,parent,w.u(w.data,p+20),w.get(p+32,'9f'),w.get(p+112,'12f')))
    return skeleton

def source(src,name):
    b=src.load(name)
    model=next(p for g,s,p in src.mesh.brres(b) if g.startswith('3DModels') and name==s)
    clips={n:motion.Clip(b[k:],player=False) for g,n,k in src.mesh.brres(b) if g.startswith('AnmChr')}
    vertices,triangles=src.mesh.vertices(model,0)
    return model,clips,vertices,triangles

def asset(src,name,vertices,triangles,surface,lines):
    data,start=model_blob(vertices,triangles,surface)
    save(src.OUT/(name+'.bcres'),data)
    lines.append(f'    {{"{name}","Item/{name}",{len(data)},{len(vertices)}}},')

def flatten(ink,base):
    # The transparent decal and the coloured body share texture coords.
    return tuple((i*ink[3]+b*(255-ink[3])+127)//255 for i,b in zip(ink[:3],base[:3]))

def life_icon(src,atlas):
    # The Wii panel mushroom has a red cap with equal green and blue
    # components. Shift its red shading to green, retaining highlights,
    # warm stem, outline and the original coverage at the edges.
    src.load('MG_RotatePanel')
    def green(r,g,b,a):
        if r>g and g<=b+8:
            return g,g+(r-g)*7//8,min(255,b+(r-g)//4),a
        return r,g,b,a
    atlas.add(20,[[green(*p) for p in row] for row in src.rgba('item_icon.1')])

def craft(src,lines,atlas):
    assets=['static constexpr NativeItem library[]={']
    m,clips,v,t=source(src,'MG_balloon')
    s=rig(src.mesh,m)
    lines.append('static constexpr short sway[][12]='+src.table([
        compact(s.at(clips['wait'],j)[0]) for j in range(clips['wait'].end)])+';')
    clamp=lambda n:max(.006,min(.994,n))
    verts=[(p,n,(clamp(u),clamp(y)),c)for j,p,n,c,(u,y) in v]
    faces=[(a,c,b) for a,b,c in t]
    for i in range(4):
        a,b=[src.rgba(f'MG_balloon{k}.{i}') for k in 'AB']
        atlas.add(13+i,b)
        surface=[[flatten(b[y][x],a[y//4][x//4])for x in range(128)]for y in range(128)]
        asset(src,f'HouseOrb{i+1}',verts,faces,surface,assets)
    m,clips,v,t=source(src,'MG_remo_cannon')
    s=rig(src.mesh,m)
    lines.append('static constexpr short recoil[][12]='+src.table([
        compact(s.at(clips['shoot'],j)[1]) for j in range(clips['shoot'].end+1)])+';')
    for key,bones,texture in [('HouseCradle',(0,2),0),('HouseTube',(1,),0),('HouseBadge',(3,),1)]:
        verts=[];tri=[];index={}
        for i,(bone,p,n,c,uv) in enumerate(v):
            if bone not in bones:continue
            if bone==2:p=(p[0],p[1]+16.6667,p[2])
            uv=tuple(clamp(1-abs((k%2)-1)) for k in uv)
            index[i]=len(verts)
            verts.append((p,n,uv,c))
        for a,b,c in t:
            if a in index:tri.append((index[a],index[c],index[b]))
        tex=[[col[:3] for col in row] for row in src.rgba(f'MG_remo_cannon.{texture}')]
        asset(src,key,verts,tri,tex,assets)
    atlas.add(17,src.rgba('MG_remo_cannon_guide.0'))
    assets.append('};')
    lines.extend(assets)
    angles=[(round(32767*sin(a*pi/180)),round(32767*cos(a*pi/180)))for a in range(-70,71)]
    lines.append('static constexpr short aim[][2]='+src.table(angles)+';')
    # High contrast controller cue. Its outline remains visible over a
    # bright wallpaper and does not require a system font or menu layout.
    for cell,ring in ((18,True),(19,False)):
        surface=[]
        for y in range(32):
            row=[]
            for x in range(32):
                r=(x-15.5)**2+(y-15.5)**2
                color=(0,0,0,0) if r>238 else (255,255,255,255)
                if ring and r<191:
                    center=abs(x-15.5)
                    glyph=7<=y<=24 and ((abs(center-1-(y-7)*.34)<1.75) or
                                           (17<=y<=19 and center<=5))
                    if not glyph:color=(21,43,77,255)
                row.append(color)
            surface.append(row)
        atlas.add(cell,surface)
    life_icon(src,atlas)

def blast(lines,atlas,src):
    generate(lines,src)
    craft(src,lines,atlas)
