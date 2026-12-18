"""Run the compiled ARM hooks against tiny stand-ins for the external game APIs.

The fixture compiles the supplied Wii clips into a blank executable. It exercises
the adapter in isolation. In-game timing and drawing need a separate playtest.
"""
from collections import Counter
import struct
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_C1_C0_2,UC_ARM_REG_FPEXC,UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_SP,UC_ARM_REG_PC,UC_ARM_REG_LR

def exercise(code,sym):
    assert code[4:8]==bytes.fromhex("0000a0e1"),'Use the NOP fixture only'
    u=Uc(UC_ARCH_ARM,UC_MODE_ARM)
    u.mem_map(0x100000,0x900000)
    assert len(code)<=0x710000,'move the fixture objects above the compiled image'
    u.mem_write(0x100000,code)
    u.reg_write(UC_ARM_REG_C1_C0_2,u.reg_read(UC_ARM_REG_C1_C0_2)|0xf00000)
    u.reg_write(UC_ARM_REG_FPEXC,0x40000000)
    def wr(addr,fmt,*v): u.mem_write(addr,struct.pack('<'+fmt,*v))
    def ptr(addr,x): wr(addr,'I',x)
    def byte(addr,x):
        wr(addr,'B',x)
        if addr==p+0x11f1:wr(p+0x457d,'B',x)
    def hook(addr,fn):
        def stub(cpu,pc,size,data):
            ret=fn(cpu.reg_read(UC_ARM_REG_R0),cpu.reg_read(UC_ARM_REG_R1),cpu.reg_read(UC_ARM_REG_R2))
            cpu.reg_write(UC_ARM_REG_R0,ret or 0)
            cpu.reg_write(UC_ARM_REG_PC,cpu.reg_read(UC_ARM_REG_LR))
        u.hook_add(UC_HOOK_CODE,stub,begin=addr,end=addr)
    frame,draw,remove,exit_course=0x2637a8,0x42b368,0x1c6628,0x42bc7c
    def call(address,arg=0):
        u.reg_write(UC_ARM_REG_SP,0x9fe000)
        u.reg_write(UC_ARM_REG_R0,arg)
        u.reg_write(UC_ARM_REG_LR,0x9ff000)
        try: u.emu_start(address,address+4,count=60000)
        except Exception:
            print('ARM call failed',hex(address),hex(u.reg_read(UC_ARM_REG_PC)),[hex(u.reg_read(r)) for r in [UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_LR]],counts)
            raise
        assert u.reg_read(UC_ARM_REG_PC)==address+4, (hex(address),hex(u.reg_read(UC_ARM_REG_PC)))
        assert u.reg_read(UC_ARM_REG_SP)==0x9fe000
        assert u.reg_read(UC_ARM_REG_R0)==arg
    p,e,cm,vt,ev,cv=0x810000,0x820000,0x830000,0x840000,0x841000,0x842000
    for i,k in enumerate(['_ZN9PlayerMgr9sInstanceE','_ZN14CourseActorMgr9sInstanceE',
                         '_ZN19ActorBgCollisionMgr9sInstanceE','_ZN7TileMgr8instanceE','_ZN4sead7HeapMgr12sInstancePtrE']):
        ptr(sym[k],0x850000+i*0x2000)
    ptr(sym['_ZN22ActorCollisionCheckMgr9sInstanceE'],cm)
    for k in ('_ZN9StageInfo9sInstanceE','_ZN11BgScrollMgr9sInstanceE','_ZN11ResourceMgr8instanceE',
              '_ZN8ScCourse9sInstanceE','_ZN14ScCourseSelect8instanceE','_ZN7PtclMgr9sInstanceE','SystemHeap','ActorHeap'):
        ptr(sym[k],0)
    byte(0x6a355c,0)
    byte(sym['isPaused'],0)
    for addr,t,id_,x in [(p,vt,1,26),(e,ev,2,66)]:
        ptr(addr,t);ptr(addr+4,id_);byte(addr+14,1)
        wr(addr+0x34,'fff',x,-160,0)
        wr(addr+0x18e,'BB',1,1)
    # ProfileId::Kuribo from pinned headers. Test one primary enemy collision box.
    wr(e+12,'H',240);ptr(cm+16,e+0x88);ptr(cm+20,e+0x88)
    ptr(e+0x88,e+0x88);ptr(e+0x88+12,e)
    wr(e+0x88+0x1c,'ffff',0,6.5,7,6.5)
    byte(e+0x88+0x1c+17,3)
    wr(p+0x88+0x1c+8,'ff',6,10.5)
    ptr(vt+0x3b0,0x880000)
    ptr(ev+0x50,0x880004);ptr(ev+0x54,0x880008)
    ptr(cv+4,0x88000c);ptr(cv+0x18,0x880010)
    counts=Counter()
    def count(k):
        counts[k]+=1
    hook(0x880000,lambda *_:0)
    hook(0x880004,lambda *_:count('remove_hurtbox'))
    hook(0x880008,lambda *_:count('restore_hurtbox'))
    hook(0x88000c,lambda *_:count('rect_destroy'))
    hook(0x880010,lambda *_:count('rect_tick'))
    playerState=0
    hook(0x4855d0,lambda *_:playerState)
    hook(sym['nngxWaitCmdlistDone'],lambda *_:count('gpu_idle'))
    hook(0x2143a0,lambda sid,*_:count('surf_'+hex(sid)))
    hook(0x2144a8,lambda sid,*_:count('loop_'+hex(sid)))
    hook(sym['_Z7playSfxjRKN4sead7Vector3IfEEb'],lambda sid,*_:count('sfx_'+hex(sid)))
    hook(sym['_ZN12RectColliderC1Ev'],lambda r,*_:ptr(r,cv))
    hook(sym['_ZN9PlayerMgr10numPlayersEv'],lambda *_:1)
    hook(sym['_ZN14CourseActorMgr10searchByIdE13ActorUniqueID'],lambda _,id_,x:e if id_==2 else 0)
    hook(sym['_ZNK19ActorBgCollisionMgr18activeListContainsERK11BgCollision'],lambda *_:1)
    hook(sym['_ZNK4sead7HeapMgr14getCurrentHeapEv'],lambda *_:0x890000)
    hook(sym['memset'],lambda a,x,n:u.mem_write(a,bytes([x&255])*n) or a)
    # The ROM-free fixture contains NOPs where ARM runtime helpers live.
    # Unsigned division is also used for the surface wave and particle phase.
    def quotient(num,den,_):
        assert den
        u.reg_write(UC_ARM_REG_R1,num%den)
        return num//den
    hook(sym['__aeabi_uidivmod'],quotient)
    hook(sym['_ZnajPN4sead4HeapEj'],lambda *_:0x910000)
    hook(sym['_ZdaPv'],lambda *_:count('texture_freed'))
    hook(sym['nngxGetPhysicalAddr'],lambda *_:0x21000000)
    for addr in {sym['__aeabi_memcpy4'],sym['memcpy']}:
        hook(addr,lambda a,x,n:u.mem_write(a,bytes(u.mem_read(x,n))) or a+n)
    def tile(_,x,y):
        u.reg_write(UC_ARM_REG_R1,int(y>=161))
        return 0
    hook(sym['_ZN7TileMgr15getTileBehaviorEjjb'],tile)
    for stem,name in [('_ZN12RectCollider5setup','rect_setup'),('_ZN11BgCollision7setType','ice_type'),
                      ('_ZN19ActorBgCollisionMgr9addToList','add'),('_ZN19ActorBgCollisionMgr14removeFromList','remove'),
                      ('_Z11spawnEffect','particle'),('_ZN5fBase13requestDelete','delete'),
                      ('_ZN22ActorCollisionCheckMgr14removeFromList','unlink_extra'),
                      ('_ZN22ActorCollisionCheckMgr9addToList','link_extra'),
                      ('_ZN4sead12TextureCtrGRC1Ev','tex_ctor'),
                      ('_ZN4sead12TextureCtrGRD1Ev','tex_done'),
                      ('_ZN14SimpleRenderer10initializeEPN4sead4HeapERK','texture_init'),
                      ('_ZN14SimpleRenderer8drawQuadERKN4sead7Vector3IfEERKNS0_7Vector2IfEES8_','quad'),
                      ('_ZN14SimpleRendererC1','renderer'),('_ZN14SimpleRendererD1','renderer_done'),
                      ('_ZN14SimpleRenderer10initializeEPN4sead4HeapEj','renderer_init'),
                      ('_ZN14SimpleRenderer11swapBuffers','swap'),('_ZN14SimpleRenderer4drawE','draw'),
                      ('_ZN14SimpleRenderer8drawQuadERKN4sead7Vector3IfEERKNS0_7Vector2IfEERKNS1_IiEES4_f','quad')]:
        matches=[addr for k,addr in sym.items() if k.startswith(stem)]
        assert len(matches)==1,(stem,matches)
        hook(matches[0],lambda *args,op=name: count(op))
    deferred=False
    def request(obj,form,_):
        assert obj==p and form<8
        count('transform')
        byte(obj+0x457d,form)
        if not deferred:byte(obj+0x11f1,form)
        return 1
    hook(0x267b68,request)
    hook(0x44de7c,lambda *_:p)
    hook(0x430c70,lambda *_:1)
    hook(0x27bf4c,lambda *_:count("star"))
    def checkFire():
        u.reg_write(UC_ARM_REG_SP,0x9fe000)
        u.reg_write(UC_ARM_REG_R0,0x850000)
        u.reg_write(UC_ARM_REG_R1,0x860000)
        wr(0x860000,'H',347)
        u.emu_start(0x26773c,0x267740,count=1000)
        assert u.reg_read(UC_ARM_REG_PC)==0x267740
        return u.reg_read(UC_ARM_REG_R0)
    def advance(n=1,shoot=False,grab=False):
        ptr(p+0x10e8,2 if grab else 0)
        for i in range(n):
            ptr(p+0x10ec,0)
            if shoot and i==0:checkFire()
            call(frame,p)
    def tap(x,y):
        wr(0x6a355c+10,'hh',x,y)
        byte(0x6a355c,1); advance(2)
        byte(0x6a355c,0); advance()
    def equip():
        tap(98,152);tap(38,160)
        assert checkFire()==0
    def freeze():
        wr(p+0x34,'f',26)
        wr(e+0x34,'ff',66,-160)
        wr(e+0x18e,'BB',1,1)
        advance(13,shoot=True)
        assert u.mem_read(e+0x18e,2)==b'\0\1',counts
    ptr(p+0x456c,0x8a1000)
    byte(p+0x11f1,1); advance(14,shoot=True)
    assert not counts
    byte(p+0x11f1,2);advance(14,shoot=True)
    assert not counts and checkFire()==1
    equip();freeze()
    call(draw)
    # Both halves must be adjacent even with the EABI helper advancing r0.
    assert code.count(bytes(u.mem_read(0x910000,32768)))==1
    assert code.count(bytes(u.mem_read(0x918000,32768)))==1
    assert not any(u.mem_read(0x920000,32768))
    assert counts['sfx_0x10004b1']==counts['sfx_0x10004b0']==1,counts
    assert counts['add']==counts['remove_hurtbox']==counts['draw']==1 and counts['quad']>=3 and counts['texture_init']==1,counts
    byte(sym['isPaused'],1)
    before=counts.copy();advance(5);assert counts==before
    byte(sym['isPaused'],0)
    advance(302)
    assert counts['restore_hurtbox']==counts['remove']==counts['rect_destroy']==1,counts
    assert u.mem_read(e+0x18e,2)==b'\1\1'
    print('PASS  simulated ARM input gate, shot, freeze, draw submissions, pause and thaw')
    freeze();wr(p+0x34,'f',52);advance(grab=True)
    assert counts['remove']==2,counts
    assert counts['sfx_0x1000097']==counts['sfx_0x10004af']==1,counts
    advance(18,grab=True)
    assert counts['add']==2 and struct.unpack('<f',u.mem_read(e+0x38,4))[0]>-150
    advance(5);assert counts['add']==2
    assert counts['sfx_0x100009a']==1
    # Release on tick five. Restore the solid shape only once the
    # launched ice is clear of the thrower's head.
    advance();assert counts['add']==2
    assert 55<struct.unpack('<f',u.mem_read(e+0x34,4))[0]<56
    advance(6);assert counts['add']==3,counts
    assert struct.unpack('<f',u.mem_read(e+0x34,4))[0]>66
    call(remove,e);assert counts['remove']==3
    advance(2);assert counts['restore_hurtbox']==1,counts
    print('PASS  simulated ARM pickup, throw, and owner deletion')
    advance(24) # finish the pose even if the thrown actor was deleted
    freeze();call(exit_course)
    assert counts['renderer_done']==counts['texture_freed']==1 and counts['restore_hurtbox']==2
    assert counts['add']==counts['remove']==counts['rect_destroy'],counts
    print('PASS  simulated ARM course exit, renderer and collision cleanup')

    assert checkFire()==1
    advance()
    assert checkFire()==0
    tap(98,152);tap(96,160)
    assert checkFire()==1
    call(exit_course)
    advance()
    assert checkFire()==1
    call(exit_course)
    print('PASS  Ice follows a retained Fire form across areas and respects switching to Fire')
    byte(p+0x11f1,0);wr(p+0x34,'f',26)
    advance()
    wr(p+0x34,'f',68)
    advance(3)
    assert counts['transform']==1 and checkFire()==0,counts
    wr(e+0x34,'ff',108,-160);wr(e+0x18e,'BB',1,1)
    ptr(p+0x10ec,2);checkFire();call(frame,p);advance(12)
    assert u.mem_read(e+0x18e,2)==b'\0\1',counts
    byte(p+0x11f1,1);advance()
    assert checkFire()==1
    call(exit_course)
    print('PASS  simulated ARM flower, change of form, ice input, damage and return to normal firing')

    byte(p+0x11f1,0)
    for i,form in enumerate([2,2,6,1,3,5,4,7,7]):
        if i==5:
            # A course with no Mega model must refuse the request.
            tap(98,152);tap(154,190)
            assert u.mem_read(p+0x11f1,1)[0]==3
            ptr(p+0x456c,0x8a1000)
            ptr(0x8a1000+0xc8,0x8a2000)
        tap(98,152)
        tap(38+(i%3)*58,160+(i//3)*30)
        assert u.mem_read(p+0x11f1,1)[0]==form,(i,counts)
    assert counts['star']==1
    print('PASS  simulated ARM nine touch choices and held tap suppression')
    assert struct.unpack_from('<I',code,0x1e3ae4)[0]>>24==0xeb
    print('PASS  course-time resource hook and simulated missing-model guard')
    # Native Mega shrink only knows how to install the three basic
    # bodies. Simulate its delayed target, active event and last draw.
    for x,y,dest in [(36,128,2),(136,128,2),(35,158,2),(94,158,2),
                     (146,158,6),(38,220,4),(94,220,7)]:
        byte(p+0x11f1,5);byte(0x8a1000+0x1c,5);advance()
        before=counts['transform']
        deferred=True
        tap(95,151);tap(x,y);advance(3)
        assert counts['transform']==before+1
        assert u.mem_read(p+0x457d,1)[0]==1
        byte(p+0x11f1,1);byte(p+0x4744,1);advance(41)
        byte(p+0x4744,0);advance(2)
        assert counts['transform']==before+1
        byte(0x8a1000+0x1c,1);advance(4)
        assert counts['transform']==before+2
        assert u.mem_read(p+0x457d,1)[0]==dest
        byte(p+0x11f1,dest);byte(0x8a1000+0x1c,dest);advance(5)
        deferred=False
    byte(0x8a1000+0x1c,0)
    print('PASS  seven Mega exits await shrink, active event and body handoff')

    # Deliberately independent of the implementation switch. Exercise an
    # actual compiled projectile collision for each expected USA Gold ID.
    normal=[240,241,243,244,250,253,254,255,316,257,275,276,277,330]
    airborne=[242,245,248,258,246,247,256,319,273,270,320,195,196]
    anchor=[318,239,279,280,283,*range(285,296),309,305,306,329]
    swim=[261,263,266,297,264,298,326,296,323,324,325]
    fast=[251,281,284,282,278,302,303,304,194,314,315,299,300,321]
    melt=[313,311,312,348,349,350,354,355,356,357]
    excluded=[259,260,317,197,301,331,*range(334,346),327,328,199]
    # Group controllers, spawners, projectiles belonging to the player,
    # an unknown ID and an empty profile must not get ice collision.
    skipped=[0,249,252,262,265,267,271,272,274,307,308,310,322,347,65535]
    freezable=normal+airborne+anchor+swim+fast
    all_ids=freezable+melt+excluded+skipped
    assert len(set(all_ids))==len(all_ids)
    ptr(sym['_ZN8ScoreMgr9sInstanceE'],0x891000)
    ptr(sym['_ZN12ActorCoinMgr9sInstanceE'],0x892000)
    hook(0x25105c,lambda *_:count('coin'))
    hook(0x42ca70,lambda *_:count('points'))
    tile_mgr=0x856000
    for pid in all_ids:
        call(exit_course)
        wr(p+0x34,'ff',26,-160)
        byte(p+0x11f1,2)
        wr(e+12,'H',pid);wr(e+0x18e,'BB',1,1)
        wr(e+0x34,'ff',60,-160)
        byte(e+0x88+0x1c+17,7 if pid in (194,195,196) else 6 if pid in melt[3:] else 3)
        byte(tile_mgr+0x160,int(pid in swim))
        wr(tile_mgr+0x18,'f',-91)
        advance()
        equip()
        before=counts.copy()
        advance(9,shoot=True)
        c=counts-before
        if pid in freezable:
            assert c['remove_hurtbox']==c['add']==1 and not c['delete'],(pid,c)
            assert u.mem_read(e+0x18e,2)==b'\0\1',(pid,c)
            if pid in swim:
                advance(85)
                assert struct.unpack('<f',u.mem_read(e+0x38,4))[0]>-149,(pid,c)
            if pid in fast:
                advance(44)
                assert u.mem_read(e+0x18e,2)==b'\1\1',(pid,c)
        elif pid in melt:
            assert c['delete']==1 and c['add']==0,(pid,c)
            assert c['coin']==c['points']==int(pid in melt[:3]),(pid,c)
        else:
            assert not c['add'] and not c['delete'] and not c['remove_hurtbox'],(pid,c)
        call(exit_course)
        if pid in freezable:
            assert (counts-before)['restore_hurtbox']==1,(pid,counts-before)
    assert counts['add']==counts['remove']==counts['rect_destroy'],counts
    print(f'PASS  ARM collision fixtures for {len(freezable)} freeze responses, {len(melt)} extinguish or cancel, {len(excluded)} immune, {len(skipped)} excluded')

    # Run actual control and action branches against one mock player.
    # Use a feet-on-ground sample followed by the airborne samples as on CTR.
    hook(0x44d840,lambda *_:None)
    hook(0x4afa20,lambda *_:1)
    def branch(pc,r0,r1=0,r2=0):
        u.reg_write(UC_ARM_REG_R1,r1)
        u.reg_write(UC_ARM_REG_R2,r2)
        u.reg_write(UC_ARM_REG_LR,pc+4)
        u.reg_write(UC_ARM_REG_SP,0x9fe000)
        u.reg_write(UC_ARM_REG_R0,r0)
        u.emu_start(pc,pc+4,count=7500)
        assert u.reg_read(UC_ARM_REG_PC)==pc+4
        return u.reg_read(UC_ARM_REG_R0)
    def keys(held,edge=0):
        ptr(p+0x10e8,held);ptr(p+0x10ec,edge)
        branch(0x1ff354,p+0x10e0)
        return struct.unpack('<II',u.mem_read(p+0x10e8,8))
    def tick(held=0,edge=0):
        pressed=keys(held,edge)
        call(frame,p)
        return pressed
    def canShoot():
        # Start, follow-up and swim/air paths all check the same two slots.
        gates=[branch(pc,p+0x10e0) for pc in (0x26c3b4,0x268bcc,0x49e160)]
        assert gates[0]==gates[1]==gates[2],gates
        return gates[0]
    def y():return struct.unpack('<f',u.mem_read(p+68,4))[0]
    byte(tile_mgr+0x160,0);ptr(p+0x1224,1);byte(p+0x11f1,1)
    wr(p+0x34,'ff',26,-160)
    wr(e+0x34,'ff',550,-160)
    ptr(p+0x456c,0x8a1000)
    advance()
    assert canShoot()==1
    tap(52,152);tap(54,129)
    assert canShoot()==1
    # Exercise the real effect selection and lifetime code with a small
    # in-memory CTR resource layout. Stub only the external effect calls.
    from unicorn.arm_const import UC_ARM_REG_R3
    mgr,sys,resources,bank,head,sets=0x940000,0x941000,0x942000,0x943000,0x944000,0x948000
    ptr(sym['_ZN7PtclMgr9sInstanceE'],mgr)
    ptr(mgr+0x14,sys);ptr(sys+4,resources);ptr(resources,bank)
    ptr(bank+12,head);ptr(bank+24,sets);ptr(sets+302*40+8,4)
    wr(head,'6I',0x44425053,11,303,0,0x73280,0x51e80)
    alive=set()
    def create_effect(system,handle,matrix):
        assert system==sys and u.reg_read(UC_ARM_REG_R3)==302
        assert struct.unpack('<IIi',u.mem_read(u.reg_read(UC_ARM_REG_SP),12))==(0,0,-1)
        obj=handle-0x34
        assert obj not in alive and len(alive)<2
        alive.add(obj);count('ice_create');return 1
    def update_effect(obj,pos,rot):
        assert obj in alive and pos and not rot
        count('ice_update');return 1
    def kill_effect(obj,*_):
        alive.remove(obj);count('ice_kill')
    hook(sym['_ZN6EffectC1Ev'],lambda obj,*_:obj)
    hook(sym['_ZN6Effect7isAliveEv'],lambda obj,*_:int(obj in alive))
    hook(sym['_ZN6Effect4killEv'],kill_effect)
    hook(sym['_ZN6Effect6updateEPKN4sead7Vector3IfEEPKNS1_IiEES4_'],update_effect)
    hook(0x46b710,create_effect)
    # A projectile probe is itself an actual queued cast. Begin with both slots clear.
    advance(30)
    assert not alive
    ptr(head+4*(8+302*7),0x5ab0c1ce)
    before=counts.copy()
    held,edge=tick(4,4)
    assert held&1 and edge&1 and not ((held|edge)&4)
    assert 3.22<y()<3.23 and not canShoot()
    ptr(p+0x1224,0)
    for _ in range(29):tick()
    diff=counts-before
    assert diff['sfx_0x10004b7']==1 and diff['sfx_0x10004d7']==2,diff
    assert not diff['sfx_0x10004b0']
    assert len(alive)==diff['ice_create']==2 and diff['ice_update']>20,diff
    # Both shots from the spin are still airborne. Reject normal throws
    # even though the spin has finished. The twirl itself stays available.
    assert not canShoot()
    tick(4,4)
    assert (counts-before)['sfx_0x10004b8']==1
    ptr(p+0x1224,1);tick()
    print('PASS  ARM Penguin touch, spin jump key translation, two shots, twirl and shoot gating')
    tap(52,152);tap(135,129)
    assert not canShoot() and not checkFire()
    before=counts.copy()
    tick(4,4)
    assert y()>0 and (counts-before)['sfx_0x10004b9']==1
    ptr(p+0x1224,0)
    for _ in range(52):tick(64)
    assert struct.unpack('<f',u.mem_read(p+24,4))[0]>1
    tick(4,4)
    assert (counts-before)['sfx_0x10004ba']==1
    tick(16,16)
    assert y()<0 and bytes(u.mem_read(p+0x1171,2))==b'\x01\x01'
    assert (counts-before)['loop_0x10004bb']==1
    ptr(p+0x1224,1);tick()
    assert (counts-before)['sfx_0x10004bc']==1
    call(exit_course)
    advance();assert not canShoot()
    byte(p+0x11f1,1);advance();assert canShoot()
    call(exit_course)
    print('PASS  ARM Propeller touch, launch, steering, gust, drill input, landing, area and damage')
    assert not alive and counts['ice_create']==counts['ice_kill']>=2,counts
    ptr(sym['_ZN7PtclMgr9sInstanceE'],0)
    print('PASS  ARM native particle group, two effect handles, updates and balanced kill calls')
    byte(p+0x11f1,1);advance()
    tap(52,152);tap(54,129)
    ptr(p+0x1224,0x38000);ptr(p+0x117c,1<<29)
    before=counts.copy()
    held,edge=tick(73,73)
    assert not ((held|edge)&1)
    assert (counts-before)['sfx_0x10004c0']==1
    for _ in range(16):tick(72)
    assert y()>1 and struct.unpack('<f',u.mem_read(p+24,4))[0]>1
    tap(52,152);tap(135,129)
    before=counts.copy()
    tick(4,4)
    assert not (counts-before)['sfx_0x10004b9'] and not canShoot()
    call(exit_course)
    assert counts['add']==counts['remove']==counts['rect_destroy']
    print('PASS  ARM Penguin paddle, underwater launch suppression and final cleanup')

    # Actual tail branches and BLs used by Gold's sound player.
    routed=[]
    hook(0x139b0c,lambda _,sid,x:routed.append(('growth',sid)) or 3)
    hook(0x48601c,lambda _,owner,sid:routed.append(('note',sid)) or 4)
    hook(0x1fa378,lambda _,sid,x:routed.append(('step',sid)))
    def note(sid,loop=False):
        return branch(0x213964 if loop else 0x213afc,0x890000,1,sid)
    def growth():
        return branch(0x278f48,0x890000,0x1000173)
    model=0x8a1000
    ptr(p+0x117c,0);ptr(p+0x1224,1);byte(p+0x11f1,1)
    advance()
    assert growth()==3 and routed.pop()==('growth',0x1000173)
    assert note(0x100019a)==4 and routed.pop()==('note',0x100019a)
    deferred=True
    tap(52,152);tap(54,129)
    before=counts.copy()
    assert growth()==3 and routed.pop()==('growth',0x10004c3)
    byte(p+0x11f1,2)
    advance(3)
    assert not (counts-before)['sfx_0x10004c3']
    deferred=False
    assert note(0x100019a)==4 and routed.pop()==('note',0x10004d6)
    assert not counts['sfx_0x10004d6']
    assert note(0x10001b4)==4 and routed.pop()==('note',0x10001b4)
    before=counts.copy()
    branch(0x1f169c,p,0x1000126)
    byte(model+0x94,1)
    branch(0x270aac,p,0x1000127)
    byte(model+0x94,0)
    assert (counts-before)['sfx_0x10004d4']==(counts-before)['sfx_0x10004d5']==1
    branch(0x1ef2f0,p,0x100015e)
    assert routed.pop()==('step',0x1000165)
    branch(0x27033c,p,0x1000132)
    assert routed.pop()==('step',0x1000132)
    print('PASS  ARM native and suit pickup routing, dry/water pipes, steps and landings')

    tap(52,152);tap(135,129)
    tick(4,4)
    ptr(p+0x1224,0)
    for _ in range(10):tick(64)
    before=counts.copy()
    byte(p+0x14ec,1)
    ptr(p+0x1180,1<<29) # cInsideDokan
    tick()
    for _ in range(11):tick(70,70)
    # The last marker still belongs to the old room. Both paths must
    # return Gold's player handle, never emit a second positional sound.
    for loop in (False,True):
        assert note(0x100019a,loop)==4 and routed.pop()==('note',0x10004d6)
        assert not (counts-before)['sfx_0x10004d6']
    tap(52,152);tap(54,129)
    assert not canShoot()
    ptr(p+0x1180,0)
    for _ in range(24):tick(4,4)
    byte(p+0x14ec,0)
    for anim in [0x12,0x13,0x14,0x29,0x35,0x45,0x52,0x58,0x59]:
        wr(model+0x1e,'H',anim)
        tick(4,4);tick()
    assert not (counts-before)['sfx_0x10004b9']
    wr(model+0x1e,'H',0)
    ptr(p+0x117c,1<<3)
    tick(4,4)
    assert not (counts-before)['sfx_0x10004b9']
    ptr(p+0x117c,0);ptr(p+0x1224,1)
    tick();tick(4,4)
    assert (counts-before)['sfx_0x10004b9']==1 and not canShoot()
    call(exit_course)
    assert note(0x100019a,True)==4 and routed.pop()==('note',0x100019a)
    print('PASS  ARM pipe and input guards, forced pound, door, vine, goal, resume and teardown')
    # A new tap during growth or damage may replace a queued choice, but
    # it must never start a second event on the same player.
    byte(p+0x11f1,1);advance()
    before=counts.copy()
    byte(p+0x4744,1)
    tap(52,152);tap(96,189) # Mini
    tap(52,152);tap(135,129) # Propeller
    assert not (counts-before)['transform']
    byte(p+0x4744,0)
    advance(4)
    assert (counts-before)['transform']==1 and not canShoot()
    byte(p+0x4744,1)
    tap(52,152);tap(96,189)
    byte(p+0x14ec,1);advance()
    byte(p+0x14ec,0);byte(p+0x4744,0);advance(5)
    assert (counts-before)['transform']==1
    byte(p+0x4744,1)
    tap(52,152);tap(96,189);advance(151)
    byte(p+0x4744,0);advance()
    assert (counts-before)['transform']==1
    byte(p+0x4744,1);tap(52,152);tap(96,189)
    call(exit_course)
    byte(p+0x4744,0);advance(5)
    assert (counts-before)['transform']==1 and (counts-before)['gpu_idle']>=1
    print('PASS  ARM latest tap, no overlapping changes, demo, timeout and cleanup cancellation')
    # Test either wall. Simulate the native controller accepting a kick
    # between the two hooks, even without a prior slide flag.
    for direction in (1,-1):
        for wasSliding in (True,False):
            ptr(p+0x1224,1);ptr(p+0x1178,0);tick()
            ptr(p+0x1224,0)
            ptr(p+0x1178,(1<<27) if wasSliding else 0)
            before=counts.copy()
            held,edge=keys((32 if direction>0 else 64)|1,1)
            assert edge&1 and held&1
            playerState=0x61b224
            ptr(p+0x1178,0)
            wr(p+0x18,'f',2.25*direction)
            wr(p+0x40,'ff',2.25*direction,3.5)
            call(frame,p)
            assert struct.unpack('<ff',u.mem_read(p+0x40,8))==(2.25*direction,3.5)
            assert struct.unpack('<f',u.mem_read(p+0x18,4))[0]==2.25*direction
            assert not (counts-before)['sfx_0x10004b9']
            playerState=0
    call(exit_course)
    print('PASS  ARM both wall kicks, native velocity retained with or without prior slide')
    # The native skid path is shared. Keep every effect except the
    # ordinary sole cloud on the live Penguin player's slip emitter.
    calls=[]
    hook(0x1d0c00,lambda who,handle,effect:calls.append((who,handle,effect)) or 7)
    cloud=lambda handle,id:branch(0x1f79c4,0,handle,id)
    ptr(p+0x1224,1);byte(p+0x11f1,1);tick()
    tap(52,152);tap(54,129)
    slip=p+0x1740
    assert cloud(slip,14)==7 and calls.pop()==(0,slip,14)
    before=counts.copy()
    wr(p+0x18,'f',3.25)
    for _ in range(9):tick(66)
    assert (counts-before)['loop_0x10004c2']>=1
    for _ in range(84):
        assert cloud(slip,14)==0 and not calls
        tick(66)
    assert cloud(slip,22)==7 and calls.pop()==(0,slip,22)
    assert cloud(p+0x17f8,14)==7 and calls.pop()==(0,p+0x17f8,14)
    for _ in range(24):tick(0)
    assert cloud(slip,14)==7 and calls.pop()==(0,slip,14)
    call(exit_course)
    assert cloud(slip,14)==7
    print('PASS  ARM 84 slide frames, ordinary dash, other emitter and input release')
    # Single-player Gold sets OutOfPlay at the splash, long before the
    # actor disappears. Its Fire-based rig stays live through both poses.
    def local_state(n,fmt='B'):
        address=sym['_ZN12_GLOBAL__N_1L'+str(len(n))+n+'E']
        return struct.unpack('<'+fmt,u.mem_read(address,struct.calcsize('<'+fmt)))[0]
    for (x,y,costume) in [(38,160,1),(54,129,2),(142,134,3)]:
        for retry in ('exit','reuse','destroy'):
            ptr(p+0x1178,0)
            byte(p+0x11f1,2)
            ptr(p+0x456c,0x8a1000)
            wr(0x8a101c,'BBH',2,0,0)
            advance()
            tap(98,152);tap(x,y);advance(8)
            assert local_state('form','I')==costume,(costume,retry)
            ptr(p+0x1178,0x202)
            for animation,duration in ((0x41,23),(0x3d,110)):
                wr(0x8a101e,'H',animation)
                advance(duration)
                tap(98,152)
                assert local_state('form','I')==costume and local_state('departing')
                assert local_state('scripted') and not local_state('picker')
            if retry=='exit':call(exit_course)
            if retry=='destroy':call(remove,p)
            ptr(p+0x1178,0)
            byte(p+0x11f1,0)
            wr(0x8a101e,'H',0)
            advance()
            assert not any((local_state('departing'),local_state('form','I'),local_state('retained','I')))
            byte(p+0x11f1,2);advance()
            assert checkFire()==1
            call(exit_course)
    print('PASS  ARM Ice, Penguin and Propeller remain dressed through death and clear on all three retry paths')
    from Graphics import exercise as graphics_test
    graphics_test(u,sym,hook,ptr,wr,call)
