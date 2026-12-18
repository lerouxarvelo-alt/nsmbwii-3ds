"""Compile a single Gold overlay, verify its hooks and create a merge report."""
import hashlib,json,os,re,shutil,struct,subprocess,sys
from pathlib import Path
from .graph import ROOT,TITLE,safe,read,clash
BASE=ROOT/'powerups'
SDK='c4ad331052eb1014b6d442f5162d4e8815f0e811'
ORIGINAL=read(BASE/'manifests/usa-gold.json')
START=0x100000

def require(cond,why):
    if not cond:raise ValueError(why)
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def _clone_api():
    # Large private overlays are usually on the same APFS volume. A clone
    # stays independent if either the build or a test profile is modified.
    if sys.platform!='darwin':return None
    import ctypes
    fn=getattr(ctypes.CDLL(None,use_errno=True),'clonefile',None)
    if fn is not None:
        fn.argtypes=[ctypes.c_char_p,ctypes.c_char_p,ctypes.c_uint]
        fn.restype=ctypes.c_int
    return fn

_clone=_clone_api()

def sync(a,b):
    if not a.is_file():raise ValueError(f'Missing input {a}')
    if b.exists() or b.is_symlink():raise ValueError(f'Two build steps requested {b.name}')
    b.parent.mkdir(parents=True,exist_ok=True)
    if _clone and a.stat().st_size>=128*1024 and not a.is_symlink():
        if _clone(os.fsencode(a),os.fsencode(b),0)==0:return
        # A volume boundary or filesystem without clones is supported too.
        if b.exists() or b.is_symlink():raise FileExistsError(b)
    shutil.copyfile(a,b)
def files(root):
    return sorted((p.relative_to(root).as_posix(),p) for p in root.rglob('*') if p.is_file() and p.name!='.DS_Store')
def target(addr,word):
    n=word&0xffffff
    return addr+8+4*(n-(1<<24) if n&0x800000 else n)
def word(buf,pc):return struct.unpack_from('<I',buf,pc-START)[0]
def branch(pc,dest,link=False):
    off=dest-pc-8
    require(not off%4 and -(1<<25)<=off<1<<25,'Invalid ARM branch span')
    return (0xeb000000 if link else 0xea000000)|((off//4)&0xffffff)
def scan(elf):
    nm=subprocess.check_output(['arm-none-eabi-nm',str(elf)],text=True)
    hooks={}
    for v,kind,a in re.findall(r'(?mi)^([0-9a-f]+) [a-z] __mw_hook_(\w+)\$(0x[0-9a-f]+)\$',nm):
        pc=int(a,16)
        require(pc not in hooks,f'Two hooks at {pc:#x}')
        hooks[pc]=(kind,int(v,16))
    return hooks

def normalize(original,code,hooks):
    """Make the order of Magwi's generated PRE stubs deterministic.

    A PRE stub is five ARM words. Retain every displaced instruction, adjust
    a PC-relative call if present, and check the return before and after.
    """
    code=bytearray(code)
    order=sorted(pc for pc,(kind,_) in hooks.items() if kind=='pre')
    def verify_stub(pc):
        a=target(pc,word(code,pc))
        require(0x56a400<=a<=0x56b000-20,'Unexpected Magwi stub address')
        save,call,pop,old,back=struct.unpack_from('<5I',code,a-START)
        require(save==0xe92d5fff and pop==0xe8bd5fff and call>>24==0xeb and
                back==branch(a+16,pc+4) and target(a+4,call)==hooks[pc][1],f'Unexpected stub at {pc:#x}')
        base=word(original,pc)
        if base>>24==0xeb:
            require(old==branch(a+12,target(pc,base),True),'Unexpected original BL')
        else:
            require(old==base and ((base>>16)==0xe92d or base in (0xe1a00000,0xe3a05000,0xe52de004)
                                    or (pc,base)==(0x25c940,0xe5950000)),
                    f'Check original instruction at {pc:#x} before adding this PRE hook')
        return a
    positions=sorted(verify_stub(i) for i in order)
    require(all(b-a==20 for a,b in zip(positions,positions[1:])),'Unexpected grouping of Magwi stubs')
    for pc,a in zip(order,positions):
        old=word(original,pc)
        if old>>24==0xeb:old=branch(a+12,target(pc,old),True)
        struct.pack_into('<I',code,pc-START,branch(pc,a))
        struct.pack_into('<5I',code,a-START,0xe92d5fff,branch(a+4,hooks[pc][1],True),0xe8bd5fff,old,branch(a+16,pc+4))
    for pc in order:verify_stub(pc)
    return bytes(code)

# A full entry replacement is only valid at a reviewed function. The
# checksum covers the entire original function including its literal pool.
REPLACEMENTS={
    (0x2182a4,'b','water-balls'):(0x44,'447f78b78a926060ff2b2ac8b7267f7d7151f009073a8a775b727b7d9cf96da7'),
}

def audit(plan,hooks,code,original):
    planned=set(plan.hooks)
    actual={f'0x{x:08x}' for x in hooks}
    require(planned==actual,'Hook list differs from the program. Check '+', '.join(sorted(planned^actual)))
    report={}
    for pc,(kind,dest) in sorted(hooks.items()):
        key=f'0x{pc:08x}'
        op=word(code,pc)
        old=word(original,pc)
        if pc==0x2f84d4 and plan.hooks[key]=='map':
            require((kind,target(pc,old))==('bl',0x28bb6c),'Wrong course selection teardown call')
        if plan.hooks[key]=='rail-blocks':
            require((pc,kind,target(pc,old))==(0x2de098,'bl',0x2a015c),'Wrong moving block dispatch')
        if plan.hooks[key]=='tilt-platforms':
            require((pc,kind,target(pc,old)) in {
                (0x29afac,'blne',0x33cd0c),(0x29b160,'bl',0x29cc84)
            },'Unexpected lift renderer or collision initializer')
        if plan.hooks[key]=='patrol-goomba':
            require((pc,kind,old) in {
                (0x1e5418,'bl',0xe12fff31), # draw via r1
                (0x1e5538,'bl',0xebfd4c9c), # state update
                (0x3d6f68,'b',0xeaff56c7)   # ground pound
            },'Unexpected Goomba handler at '+key)
        if plan.hooks[key]=='remote-lifts':
            require((pc,kind,target(pc,old))==(0x29b37c,'bl',0x1387b0),'Wrong rail state dispatch')
        expected={'pre':0xea,'b':0xea,'bl':0xeb,'bleq':0x0b,'blne':0x1b}[kind]
        require(op>>24==expected,f'Invalid patched instruction at {key}')
        if kind!='pre':
            # Preserve the exact virtual call, register and feature owner at each site.
            virtual=(plan.hooks[key]=='mount' and (pc,kind,old)==(0x27c758,'bl',0xe12fff33)) or (
                plan.hooks[key]=='larry-clips' and (pc,kind,old)==(0x3b83c4,'bl',0xe12fff31)) or (
                plan.hooks[key]=='larry-blocks' and (pc,kind,old)==(0x3b95e8,'bl',0xe12fff31)) or (
                plan.hooks[key]=='patrol-goomba' and (pc,kind,old)==(0x1e5418,'bl',0xe12fff31))
            replacement=REPLACEMENTS.get((pc,kind,plan.hooks[key]))
            if replacement:
                size,signature=replacement
                require(hashlib.sha256(original[pc-START:pc-START+size]).hexdigest()==signature,
                        f'Unexpected function body at {key}')
                require(all(pc+4*i not in hooks for i in range(1,size//4)),
                        f'Another hook changes a function replaced at {key}')
            require(replacement or virtual or old>>24==expected,f'Wrong base branch at {key}')
            require(target(pc,op)==dest,f'Hook at {key} has an invalid target')
        report[key]={'feature':plan.hooks[key],'kind':kind,'word':f'0x{op:08x}','target':f'0x{target(pc,op):08x}',
                     'handler':f'0x{dest:08x}'}
        if kind!='pre':
            if replacement:report[key]['original_function_sha256']=replacement[1]
            else:report[key]['original_target']=f'blx r{old & 15}' if virtual else f'0x{target(pc,old):08x}'
    return report

def extensions(catalog,plan,source):
    calls={'tick':[],'clear':[]}
    lines=['#pragma once']
    for name,folder in plan.addons.items():
        info=catalog.features[name]
        if 'header' not in info:continue
        for h in sorted(folder.rglob('*.hpp')):
            rel=h.relative_to(folder)
            safe(rel.as_posix())
            sync(h,source/'addons'/name/rel)
        lines.append(f'#include "addons/{name}/{info["header"]}"')
        for event,fn in info.get('callbacks',{}).items():
            calls[event].append('    '+fn+('(p);' if event=='tick' else '();'))
    lines+=['namespace extensions {','static void tick(PlayerObject* p){','    (void)p;',*calls['tick'],'}',
            'static void clear(){',*calls['clear'],'}','}']
    (source/'Extensions.hpp').write_text('\n'.join(lines)+'\n')

def compile_code(plan,catalog,env,work,output,generated,debug):
    for tool in ('magwi','arm-none-eabi-gcc','arm-none-eabi-g++','arm-none-eabi-nm'):
        require(shutil.which(tool),f'Missing {tool}. See docs/BUILDING.md')
    stage=work/'arm'
    src=stage/'source'
    src.mkdir(parents=True)
    sdk=env['headers']
    rev=subprocess.check_output(['git','-C',str(sdk),'rev-parse','HEAD'],text=True).strip()
    require(rev==SDK,'Use the pinned SDK commit in docs/BUILDING.md')
    for name in ('code.bin','exheader.bin'):
        file=env['gold']/name
        require(digest(file)==ORIGINAL[name]['base'],f'{name} does not match the supported USA digital Gold build')
        sync(file,stage/'original'/name)
    shutil.copytree(sdk/'include',stage/'include')
    sync(sdk/'symbols.ld',stage/'symbols.ld')
    for rel in ('Loader.cpp','sys/Svc_asm.s'):sync(sdk/'source'/rel,src/Path(rel).name)
    for h in sorted((BASE/'src').glob('*.hpp')):
        if 'suits' in plan or h.name in {'Copy.hpp','IceCore.hpp','SuitCore.hpp','DynamicGfx.hpp'}:sync(h,src/h.name)
    # Source groups can be shared. An include is inert until the selected
    # runtime references it. The linked hook list must match the plan.
    shared={'engine','picker','suits','spin','map','events','stock','frost','unlocks','houses','panels','blast'}
    for name in sorted(shared|set(plan.selected)):
        for f in sorted((ROOT/'modules'/name).glob('*.hpp')):
            require(not (src/f.name).exists(),f'Duplicate C++ include name {f.name} in {name}')
            sync(f,src/f.name)
    if 'music' in plan:
        for f in ('WiiMusic.hpp','MusicRoutes.inc'):sync(ROOT/'music'/f,src/f)
    for file in generated:sync(file,src/file.name)
    extensions(catalog,plan,src)
    macros=catalog.features.keys()|{'frost','picker','stock','events','suits','engine'}
    entry='SuitHost.hpp' if 'suits' in plan else 'Host.hpp'
    (src/'NSMB2.cpp').write_text(('#define TWIN_DEBUG 1\n' if debug else '')+plan.macros(macros)+f'#include "{entry}"\n')
    subprocess.run(['magwi'],cwd=stage,check=True)
    build=stage/'build'
    hooks=scan(build/'out.elf')
    original=(stage/'original/code.bin').read_bytes()
    code=normalize(original,(build/'code.bin').read_bytes(),hooks)
    report=audit(plan,hooks,code,original)
    ex=bytearray((build/'exheader.bin').read_bytes())
    if 'map' in plan:ex[0x248]|=0x80 # FS access for the isolated SD journal
    (output/'exheader.bin').write_bytes(ex)
    (output/'code.bin').write_bytes(code)
    return report

def finalize(plan,output,ledger,debug,slot=None):
    r=plan.report()
    r.update(hook_details=ledger,debug=bool(debug),slot=slot,sha256={n:digest(p) for n,p in files(output)})
    paths={}
    for n in r['sha256']:
        if n in ('exheader.bin','code.bin'):continue
        require(n.startswith('romfs/'),f'Unexpected output {n}')
        path=n[6:]
        owner='courses' if slot and path=='Course/1-1.sarc' else next((v for k,v in plan.files.items() if clash(path,k)),None)
        require(owner,'Unclaimed overlay '+n)
        paths[path]=owner
    r['files']=paths
    (output/'build.json').write_text(json.dumps(r,indent=2)+'\n')
    verify(output)

def verify(path):
    r=read(path/'build.json')
    require(r['format']==1 and r['title']==TITLE,'Expected a USA digital Gold build')
    members={n:p for n,p in files(path) if n!='build.json'}
    require(set(members)==set(r['sha256']),'File list differs from this build')
    if 'world-one' in r['enabled']:
        from .preview import require_courses,later_world_asset
        prefix='romfs/Course/'
        require_courses({k[len(prefix):] for k in members if k.startswith(prefix)},'friends' in r['enabled'])
        for key in members:
            if key.startswith('romfs/'):
                require(not later_world_asset(key[6:]),'Unexpected later-world file '+key)
    for name,p in members.items():
        require(r['sha256'][name]==digest(p),f'Hash mismatch for {name}')
    require(set(r['hook_details'])==set(r['hooks']),'Missing hook details')
    if not r['hooks']:return
    code=(path/'code.bin').read_bytes()
    for addr,desc in r['hook_details'].items():
        pc=int(addr,0)
        current=word(code,pc)
        require(current==int(desc['word'],0) and target(pc,current)==int(desc['target'],0),f'Unexpected branch at {addr}')
        if desc['kind']=='pre':
            stub=target(pc,current)
            require(target(stub+4,word(code,stub+4))==int(desc['handler'],0) and
                    target(stub+16,word(code,stub+16))==pc+4,f'Bad trampoline for {addr}')
