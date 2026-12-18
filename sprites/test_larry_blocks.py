"""Validate the private Wii Larry block conversion against both source meshes."""
from math import isclose,sqrt
from struct import unpack_from

import larry_blocks as lb


def area(points,faces):
    result=0.
    for face in faces:
        a,b,c=(points[k] for k in face)
        x=[u-v for u,v in zip(a,b)]
        y=[u-v for u,v in zip(c,b)]
        result+=.5*sqrt(sum((x[k]*y[k-1]-y[k]*x[k-1])**2 for k in range(3)))
    return result


def test():
    directory=lb.source()
    for size,radius in (('M',32),('L',40)):
        assert lb.tracks(directory,size)==(999,240,5.)
        mdl=directory['3DModels','boss_larry_block_'+size]
        original=0.
        for section in range(2):
            points,faces=lb.w.vertices(mdl,section)
            original+=area([p[1] for p in points],faces)
        points,faces,split=lb.mesh(directory,size)
        assert 0<split<len(points)<4096
        # Subdivision for projected light does not change the Wii silhouette,
        # coverage, texture wrap, joint split or cap height.
        assert all(0<=x<=1 for p,n,uv,c in points for x in uv)
        assert all((a<split)==(b<split)==(c<split) for a,b,c in faces)
        assert isclose(area([p[0] for p in points],faces),original,rel_tol=1e-5)
        for axis,extent in ((0,radius),(1,56),(2,radius)):
            coords=[p[0][axis] for p in points]
            assert abs(min(coords)+extent)<.001 and abs(max(coords)-extent)<.001
        assert min(p[0][1] for p in points[:split])>=25.99
        assert max(p[0][1] for p in points[split:])<=26.01
        model,(count,vertex,n,limit,rest,fx)=lb.generate_model(directory,size)
        assert count==len(model)==unpack_from('<I',model,12)[0]
        assert (limit,n)==(split,len(points))
        assert unpack_from('<I',model,0x9e0)[0]==n*36
        assert unpack_from('<I',model,0x9e4)[0]+0x9e4==vertex
        assert rest+16*n==fx and fx+13312<=count
        assert model[0:4]==b'CGFX'
        assert unpack_from('<I',model,0x834)[0]&0xfff==3
        assert unpack_from('<I',model,0x83c)[0]==0x20
        assert unpack_from('<I',model,0x840)[0]&0xffff==8


if __name__=='__main__':
    test()
    print('Larry block source clips, area, bounds, seams, material and payload verified.')
