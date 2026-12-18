"""Orthographic test raster of the ARM skin/pose buffers. Developer check only."""
from rider_assets import *
import zlib,binascii
def draw(tex,verts,tris,x0,y0,scaleFactor=4):
    yaw=M(Q((0,70,0)))
    projected=[]
    for pos,nrm,uv,col in verts:
        q=vec(yaw,pos);n=vec(yaw,nrm)
        projected.append((x0+q[0]*scaleFactor,y0-q[1]*scaleFactor,q[2],uv[0],uv[1],
                         max(.2,min(1.3,.68+.42*(.4*n[2]+.7*n[1]-.45*n[0])))*col[0]/255))
    for ia,ib,ic in tris:
        a,b,c=projected[ia],projected[ib],projected[ic]
        dx1,dy1=b[0]-a[0],b[1]-a[1]
        dx2,dy2=c[0]-a[0],c[1]-a[1]
        area=dx1*dy2-dy1*dx2
        if abs(area)<=.01:continue
        for y in range(max(0,math.floor(min(a[1],b[1],c[1]))),min(h,math.ceil(max(a[1],b[1],c[1])))):
            for x in range(max(0,math.floor(min(a[0],b[0],c[0]))),min(width,math.ceil(max(a[0],b[0],c[0])))):
                q=((x+.5-a[0])*dy2-(y+.5-a[1])*dx2)/area
                r=((y+.5-a[1])*dx1-(x+.5-a[0])*dy1)/area
                p=1-q-r
                if min(p,q,r)<-.0001:continue
                z=p*a[2]+q*b[2]+r*c[2]
                if z<=depth[y][x]:continue
                depth[y][x]=z
                u,t,lum=[p*a[i]+q*b[i]+r*c[i]for i in (3,4,5)]
                def at(c,n):return min(n-1,int(n*(1-abs(1-c%2))))
                pixels[y][x]=tuple(max(0,min(255,round(k*lum)))for k in tex[at(t,len(tex))][at(u,len(tex[0]))])

def player(matrix,x0,y0):
    m=struct.iter_unpack('<12f',matrix)
    pose=[tuple(tuple(q[i*4:i*4+4])for i in range(3))for q in m]
    nodes=w.groups('MB_model',1)
    offsets={n:w.get(p+56,'3f')for n,p in nodes.items()}
    parents={n:next((n0 for n0,p0 in nodes.items() if p0==p+w.s(w.data,p+92)),None)for n,p in nodes.items()}
    mats={'mario_all_root':affine(I,ZERO)}
    for joint,mat in zip(motion.ORDER,pose):
        parent=mats[parents[joint]]
        t=transform(parent,offsets[joint]) if joint!='skl_root' else tuple(row[3]for row in mat)
        mats[joint]=affine(mul(tuple(row[:3]for row in parent),tuple(row[:3]for row in mat)),t)
    for key,idx in [('MB_model',0),('MH_model',0),('MH_model',1),('MH_model',2),('MH_model',3)]:
        v,t=w.vertices(key,idx)
        verts=[]
        for j,p,n,col,(u,vv) in v:
            mat=mats[motion.ORDER[j] if key=='MB_model' else 'face_1']
            verts.append((transform(mat,p),transform(mat,n,False),(u,vv),col))
        draw(body_tex if key=='MB_model' else eye if idx==1 else head,verts,t,x0,y0)

def chunk(tag,data):
    return struct.pack('>I',len(data))+tag+data+struct.pack('>I',binascii.crc32(tag+data)&0xffffffff)

def preview():
    global body_tex,eye,head,width,h,pixels,depth
    width,h=1024,482
    depth=[[-999]*width for _ in range(h)]
    pixels=[[(85,170,217) if y%241<211 else (51,129,81)]*width for y in range(h)]
    a=Assets()
    w.load(load_wii(OBJECT/'Mario.arc')['g3d/model.brres'])
    body_tex=w.cmpr('player_body.0');head=w.cmpr('player_head.0');eye=w.cmpr('player_eye.0')
    poses=[(108,211),(320,211),(550,211),(165,452),(620,452),(815,211),(-200,211)]
    blob=(OUTPUT/'framebuffer.bin').read_bytes()
    model=(OUTPUT/'WiiYoshi.bcres').read_bytes()
    vs=gear.word(model,0x9e4)+0x9e4
    stride=1676*36+15*48
    for i,(x,y) in enumerate(poses):
        if x<0:continue
        vertices=[]
        for j,(bone,_,_,color,uv,gg) in enumerate(a.mesh):
            q=struct.unpack_from('<8f',blob,i*stride+j*36)
            vertices.append((q[:3],q[3:6],q[6:8] if gg in (1,3) else uv,color))
        draw(a.texture,vertices,a.triangles,x,y)
        player(blob[i*stride+1676*36:(i+1)*stride],x,y)
    pix=b''.join(bytes([0])+bytes(v for px in row for v in px)for row in pixels)
    png=bytes.fromhex('89504e470d0a1a0a')+chunk(b'IHDR',struct.pack('>2I5B',width,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(pix))+chunk(b'IEND',b'')
    (OUTPUT/'preview.png').write_bytes(png)
if __name__=='__main__':preview()
