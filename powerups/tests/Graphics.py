"""Hardware regression tests in the ROM-free ARM fixture.

Only system RAM is mapped. A CPU access to any video-memory address traps.
"""
from unicorn.arm_const import UC_ARM_REG_R3
import struct

def exercise(u,sym,hook,ptr,wr,call):
    def read(k):return int.from_bytes(u.mem_read(k,4),'little')
    def private(key):return sym['_ZN12_GLOBAL__N_1L'+str(len(key))+key+'E']
    # Exercise the item draw branch that used to store into GPU-only memory.
    u.mem_map(0x14000000,0x400000)
    item=0x14001000
    owner,model,vtable=0x14100000,0x14100100,0x14100300
    ptr(owner+4,0x5cb)
    ptr(private('owner'),0x5cb)
    wr(private('session'),'B',1)
    wr(private('flower'),'B',0)
    wr(private('marker'),'4f',0,0,6,14)
    ptr(sym['_ZN8Renderer9sInstanceE'],0x14100800)
    ptr(model,vtable)
    ptr(vtable+8,0x88f100)
    ptr(vtable+16,0x88f104)
    hook(0x88f100,lambda *_:0x14100700)
    hook(0x88f104,lambda *_:0)
    hook(0x1b2224,lambda *_:0)
    hook(0x1b49b8,lambda *_:0x14100600)
    draws=[]
    hook(0x429a1c,lambda r,w,_:draws.append(w))
    hook(0x1c701c,lambda player,*_:player)
    pickup=private('tryOn')+36
    ptr(pickup+8,model)
    ptr(pickup+12,item)
    wr(pickup+16,'4fB',5,1,8,18,1)
    base=item+0x5980
    rotor=base+335*36
    u.mem_write(item,bytes([0x6b])*44288)
    ptr(item+12,44288)
    ptr(item+0x9e0,477*36)
    ptr(item+0x9e4,0x5980-0x9e4)
    ptr(item+0x9e8,0x1f46420c-335*36)
    flushed=[]
    hook(0x542654,lambda start,n,_:flushed.append(start) or start)
    def render(t):
        ptr(private('frame'),t)
        prior=bytes(u.mem_read(rotor,36*142))
        call(0x1c55e8,owner)
        assert bytes(u.mem_read(rotor,36*142))==prior
        call(0x13a4b8,0x14000000)
        assert flushed.pop()==0x14000000
        return bytes(u.mem_read(rotor,36*142))
    before=bytes(u.mem_read(item,44288))
    render(25)
    assert bytes(u.mem_read(item,44288))==before
    ptr(item+0x9e8,0)
    ptr(item+0x9e4,0x5980-0x9e4+4)
    assert render(25)==bytes([0x6b])*(36*142)
    ptr(item+0x9e4,0x5980-0x9e4)
    before=bytes(u.mem_read(item,44288))
    a=render(2)
    b=render(26)
    assert a!=b and a==render(62)
    assert len(draws)==5 and set(draws)=={0x14100700}
    for j in range(142):
        assert a[j*36+24:j*36+36]==bytes([0x6b])*12
        assert all(abs(v)<100 for v in struct.unpack_from('<6f',a,j*36))
    after=bytes(u.mem_read(item,44288))
    assert before[:rotor-item]==after[:rotor-item] and before[0x5980+477*36:]==after[0x5980+477*36:]
    print('PASS  ARM Propeller pickup, no VRAM access, exact 60-frame loop and all blade boundaries')

    # Model resource validation and lifetime. The first two allocations
    # deliberately fail so the game must keep the original buffers in place.
    heap,vt,mgr,res=0x14104000,0x14104200,0x14105000,0x14109000
    ptr(sym['SystemHeap'],heap)
    ptr(heap,vt)
    ptr(vt+20,0x88f200)
    ptr(vt+24,0x88f204)
    ptr(sym['_ZN11ResourceMgr8instanceE'],mgr)
    ptr(mgr+0x2c10,res)
    allocations=[0,0x14200004,0x14200000,0x14220000]
    freed=[]
    calls=[]
    def request(h,size,alignment):
        assert (h,size,alignment)==(heap,97792,128)
        return allocations.pop(0)
    def location(r,a,b):
        assert a==b==u.reg_read(UC_ARM_REG_R3)==0x10000
        calls.append(r)
    hook(0x88f200,request)
    hook(0x88f204,lambda h,p,_:freed.append(p))
    hook(0x1b0498,location)
    for n in range(2):
        model=0x14020000+n*0x60000
        length=(317312,356096)[n]
        d=0x14200000+n*0x20000
        resource=res+n*0x1b4
        fields=[(0x4784,0x478c,71040,0),(0x474c,0x4764,12960,71040),
                (0x49d4,0x49dc,1728,84096),(0x499c,0x49b4,168,85888),
                (0x4bb4,0x4bcc,348 if n else 354,86144),(0x4dcc,0x4de4,345,86528),
                (0xd97c,0xd98c,10880,86912)]
        ptr(resource+4,model)
        ptr(model,0x58464743)
        ptr(model+12,length)
        for j,(sz,dev,size,offset) in enumerate(fields):
            ptr(model+sz,size)
            ptr(model+sz+4,0xf000+offset-sz-4)
            ptr(model+dev,0)
            u.mem_write(model+0xf000+offset,bytes([j+2+n*7])*size)
        ptr(model+0xd98c,0x1f46420c)
        call(0x1b0568,resource)
        assert len(calls)==n
        ptr(model+0xd98c,0)
        snapshot=bytes(u.mem_read(model,length))
        if not n:
            call(0x1b0568,resource)
            call(0x1b0568,resource)
            assert freed==[0x14200004] and not calls and bytes(u.mem_read(model,length))==snapshot
        for repeat in range(2):
            call(0x1b0568,resource)
            call(0x1b0568,resource)
            assert len(calls)==n+1+repeat
            for j,(sz,dev,size,offset) in enumerate(fields):
                assert (model+sz+4+read(model+sz+4))&0xffffffff==d+offset
                assert read(model+dev)==0 and not (d+offset)&127
                logical=((30560,5220,864,72,354,345,10880),(30760,5172,864,72,348,345,10880))[n][j]
                used=size if j in (0,2) else logical
                expected=bytes([j+2+n*7])*used+bytes(size-used)
                assert u.mem_read(d+offset,size)==expected,(n,j,used,size)
            if repeat==0:u.mem_write(model,snapshot)
        calls.pop()
    assert not allocations
    print('PASS  ARM model resource bounds, failed allocations, both characters and room reuse')
