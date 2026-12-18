#!/usr/bin/env python3
"""Rehearse Magwi on blank ARM instructions or build from verified local user files."""
from pathlib import Path
import argparse, hashlib, json, os, shutil, struct, subprocess, sys, tempfile
ROOT=Path(__file__).resolve().parents[1]
from artwork import render
SDK_COMMIT='c4ad331052eb1014b6d442f5162d4e8815f0e811'
MANIFEST=json.loads((ROOT/'manifests/usa-gold.json').read_text())
HASHES={k:v['base'] for k,v in MANIFEST.items() if 'original' not in v}
POINTS={0x1b0568:'_ZN8Resource20setupResGraphicsFileEP9AllocatorPS_b',0x429a1c:'_ZN8Renderer9drawModelEP20SkeletalModelWrapper',0x47d550:'_ZN3m2d17EmbedLayoutBase_c6updateEv',0x2637a8:'_ZN12PlayerObject14executeLastAllEv',0x42b368:'_ZN8ScCourse6onDrawEv',
        0x1c6628:'_ZN5fBase10deletePackEv',0x42bc7c:'_ZN8ScCourse8onDeleteEv'}

def require(ok,message):
    if not ok: raise SystemExit(message)

def fixture(folder):
    header=bytearray(2048)
    header[:8]=b'ICE-TEST'
    struct.pack_into('<III',header,16,0x100000,0x46b,0x46a400)
    struct.pack_into('<III',header,32,0x56b000,0x70,0x70000)
    struct.pack_into('<IIII',header,48,0x5db000,0x35,0x35000,0xb4dd4)
    (folder/'exheader.bin').write_bytes(header)
    (folder/'code.bin').write_bytes(struct.pack('<I',0xe1a00000)*(0x510000//4))

def verified(src,dst):
    for name,digest in HASHES.items():
        file=src/name
        require(file.is_file(),f'Missing {name}. Supply a folder with both USA Gold files.')
        data=file.read_bytes()
        require(hashlib.sha256(data).hexdigest()==digest,f'{name} does not match USA Gold. No patch written.')
        (dst/name).write_bytes(data)

def verify_romfs(root):
    checked=set()
    for info in MANIFEST.values():
        name=info.get('original')
        if not name or name in checked:
            continue
        file=root/name
        require(file.is_file(),f'Missing RomFS file {name}.')
        require(hashlib.sha256(file.read_bytes()).hexdigest()==info['base'],
                f'{name} does not match the supported USA Gold release.')
        checked.add(name)

def order_hooks(code,original):
    """Magwi 0.1.4 emits the pre-hook stubs in hash-map order.
    Reorder the verified 20-byte stubs to match the tested release.
    Preserve all destinations, including the entrypoint's displaced BL.
    """
    order=(0x42b368,0x42bc7c,0x2637a8,0x47d550,0x429a1c,0x1c6628,0x1b0568,0x100000)
    require(set(order)==set(POINTS)|{0x100000},'Update hook list.')
    base=0x100000
    word=lambda a,pos:struct.unpack_from('<I',a,pos-base)[0]
    def dest(pc,op):
        n=op&0xffffff
        return pc+8+4*(n-(1<<24) if n&0x800000 else n)
    def jump(pc,addr,link=False):
        d=addr-pc-8
        require(d%4==0 and -(1<<25)<=d<(1<<25),'Branch range.')
        return (0xeb000000 if link else 0xea000000)|((d//4)&0xffffff)
    def paths(a):
        result={}
        for pc in order:
            op=word(a,pc)
            require(op>>24==0xea,'Missing pre-hook.')
            at=dest(pc,op)
            require(0x56a400<=at<=0x56b000-20,'Unexpected loader address.')
            save,call,restore,old,back=struct.unpack_from('<5I',a,at-base)
            require((save,restore)==(0xe92d5fff,0xe8bd5fff) and call>>24==0xeb and
                    back==jump(at+16,pc+4),'Unexpected Magwi stub.')
            moved=word(original,pc)
            if moved>>24==0xeb:
                require(old==jump(at+12,dest(pc,moved),True),'Displaced call.')
            else:
                allowed=(0xe1a00000,0xe3a05000) if pc==0x42bc7c else (
                    0xe1a00000,0xe52de004,0xe92d4030,0xe92d4010,0xe92d4070,0xe92d41f0,0xe92d4fff)
                require(old==moved and old in allowed,'Unsupported displaced instruction.')
            result[pc]=(at,dest(at+4,call),moved)
        return result
    old=paths(code)
    positions=sorted(i[0] for i in old.values())
    require(all(b-a==20 for a,b in zip(positions,positions[1:])),'Unexpected stub grouping.')
    new=bytearray(code)
    for pc,at in zip(order,positions):
        _,target,original_op=old[pc]
        op=jump(at+12,dest(pc,original_op),True) if original_op>>24==0xeb else original_op
        struct.pack_into('<I',new,pc-base,jump(pc,at))
        struct.pack_into('<5I',new,at-base,0xe92d5fff,jump(at+4,target,True),
                         0xe8bd5fff,op,jump(at+16,pc+4))
    verify=paths(new)
    require(all(old[pc][1:]==verify[pc][1:] for pc in order),'Hook relocation mismatch.')
    return bytes(new)

def run():
    ap=argparse.ArgumentParser(description=__doc__)
    g=ap.add_mutually_exclusive_group(required=True)
    g.add_argument('--rehearse',action='store_true',help='Use a disposable fixture, never output a playable patch')
    g.add_argument('--input',type=Path,help='Folder containing your extracted USA Gold files')
    ap.add_argument('--out',type=Path,help='New private directory for patched files. Required with --input.')
    ap.add_argument('--arm-test',action='store_true',help='Run CPU simulation on the rehearsal build. Requires Python unicorn.')
    ap.add_argument('--wii-source',type=Path,default=ROOT/'private/wii',
                    help='Directory prepared by tools/wii_inputs.py (default private/wii)')
    ap.add_argument('--romfs',type=Path,help='Optional extracted Gold RomFS root. Add the menu, sound, and player overlays.')
    args=ap.parse_args()
    require(__debug__,'Run without -O so structural checks are enabled.')
    require((args.input is not None)==(args.out is not None),'Use --out only with --input. Both are required for real files.')
    require(not args.arm_test or args.rehearse,'CPU tests use a blank fixture only.')
    require(not(args.rehearse and args.romfs),'Use --romfs with --input and --out.')
    if args.out: require(not args.out.exists(),'Choose a new output directory. Existing files are left intact.')
    if args.romfs: verify_romfs(args.romfs)
    require((args.wii_source/'Animations').is_dir(),'Prepare --wii-source with tools/wii_inputs.py first.')
    with tempfile.TemporaryDirectory(prefix='ice-flower-') as td:
        stage=Path(td)
        private=stage/'original'
        private.mkdir()
        if args.rehearse: fixture(private)
        else: verified(args.input,private)
        for exe in ['magwi','arm-none-eabi-gcc','arm-none-eabi-g++','arm-none-eabi-nm']:
            require(shutil.which(exe),f'Missing {exe}. See docs/BUILDING.md for tools.')
        require(os.getenv('NSMB2_HEADERS'),'Set NSMB2_HEADERS to your SMBNext/nsmb2-headers checkout.')
        sdk=Path(os.environ['NSMB2_HEADERS']).resolve()
        require((sdk/'include').is_dir(),'Set NSMB2_HEADERS to your SMBNext/nsmb2-headers checkout.')
        rev=subprocess.check_output(['git','-C',str(sdk),'rev-parse','HEAD'],text=True).strip()
        require(rev==SDK_COMMIT,'Use the pinned SDK revision in docs/BUILDING.md.')
        shutil.copytree(sdk/'include',stage/'include')
        shutil.copyfile(sdk/'symbols.ld',stage/'symbols.ld')
        shutil.copytree(ROOT/'src',stage/'source')
        ui=render(stage/'art',args.wii_source/'Inventory' if args.romfs else None)
        shutil.copyfile(stage/'art/src/FrostAtlas.hpp',stage/'source/FrostAtlas.hpp')
        from motion import write
        write(stage/'source'/'WiiTracks.hpp',args.wii_source)
        import gear,items,wind
        wind.write(stage/'source'/'WiiWind.hpp',args.wii_source)
        items.write(stage/'source'/'WiiItems.hpp',args.wii_source)
        gear.write(stage/'source'/'WiiMeshes.hpp',args.wii_source)
        for path in ['Loader.cpp','sys/Svc_asm.s']:
            shutil.copyfile(sdk/'source'/path,stage/'source'/Path(path).name)
        # Retain normal course-resource lifetimes. Verify the resource
        # list and all BLs before generating a real USA Gold overlay.
        if not args.rehearse:
            data=(private/'code.bin').read_bytes()
            require(struct.unpack_from('<II',data,0x488010)==(0x61e0f4,2),'Unexpected Mega entry.')
            for pos,to in ((0x1f79c4,0x1d0c00),(0x13a4b8,0x542654),(0x350af8,0x41052c),(0x41bda8,0x4ad8d0),(0x2934bc,0x293300),
                           (0x1d2bc4,0x41bcb8),(0x41e3a0,0x429a1c),(0x2c85ac,0x3151e8),(0x2e3ae4,0x2e3d84),(0x243e08,0x344fb0),(0x1ff354,0x44d840),
                           (0x213964,0x48601c),(0x213afc,0x48601c),(0x27033c,0x1fa378),(0x270aac,0x1fa378),
                           (0x26c3b4,0x4afa20),(0x2675fc,0x1f4060),(0x26773c,0x430c70),(0x1c55e8,0x1c701c)):
                op=struct.unpack_from('<I',data,pos-0x100000)[0]
                require(op==(0xeb000000|(((to-pos-8)//4)&0xffffff)),'Unexpected call at '+hex(pos))
            for pos,to in ((0x1ef2f0,0x1fa378),(0x1f169c,0x1fa378),(0x278f48,0x139b0c)):
                op=struct.unpack_from('<I',data,pos-0x100000)[0]
                require(op==(0xea000000|(((to-pos-8)//4)&0xffffff)),'Unexpected player sound branch at '+hex(pos))
        subprocess.run(['magwi'],cwd=stage,check=True)
        build=stage/'build'
        nm=subprocess.check_output(['arm-none-eabi-nm',str(build/'out.elf')],text=True)
        symbols={line.split()[2]:int(line.split()[0],16) for line in nm.splitlines() if len(line.split())==3}
        code=order_hooks((build/'code.bin').read_bytes(),(private/'code.bin').read_bytes())
        (build/'code.bin').write_bytes(code)
        for address,name in POINTS.items():
            offset = {"_ZN5fBase10deletePackEv":4,"_ZN8ScCourse8onDeleteEv":0x24}.get(name,0)
            require(symbols.get(name)==address-offset,f'Wrong symbol map at {name}.')
            op=struct.unpack_from('<I',code,address-0x100000)[0]
            require(op>>24==0xea,f'Expected a branch at {name}.')
            require(any(k.lower().startswith(f'__mw_hook_pre${address:#010x}$') for k in symbols),f'Missing hook at {name}.')
        require(symbols.get('_ZN14CourseActorMgr6createEPN9ActorBase10CreateInfoE')==0x430c70,'Wrong shooting routine.')
        require(struct.unpack_from('<I',code,0x16773c)[0]>>24==0xeb,'Missing fire input redirect.')
        require(symbols.get('_ZN5fBase8drawPackEv')==0x1c701c,'Wrong actor draw routine.')
        require(struct.unpack_from('<I',code,0xc55e8)[0]>>24==0xeb,'Missing actor draw redirect.')
        for call in (0x1f79c4,0x13a4b8,0x350af8,0x41bda8,0x2934bc,0x1d2bc4,0x41e3a0,0x2c85ac,0x243e08,0x1ff354,0x2675fc,0x268bcc,0x49e160,0x26c3b4,0x2e3ae4,0x213964,0x213afc,0x27033c,0x270aac):
            require(struct.unpack_from('<I',code,call-0x100000)[0]>>24==0xeb,'Missing player motion redirect.')
        for pc in (0x1ef2f0,0x1f169c,0x278f48):
            require(struct.unpack_from('<I',code,pc-0x100000)[0]>>24==0xea,'Missing player sound redirect.')
        if not args.rehearse:require(code[0x488014]==2,'Wrong Mega load mode.')
        print('Verified seven ARM hooks, player, projectile and actor draw redirects, and Mega resources.',flush=True)
        if args.rehearse:
            if args.arm_test:
                # Run only against a newly generated NOP fixture.
                sys.path.insert(0,str(ROOT/'tests'))
                from ARM import exercise
                exercise(code,symbols)
            print('Synthetic check only. No game or installable patch produced.')
        else:
            if args.romfs:
                import hud,sound,stock
                interface=build/'romfs/Layout/PlaySceneInfoMeter.arc'
                bank=build/'romfs/Sound/BigRedSound.bcsar'
                for path in (interface,bank):path.parent.mkdir(parents=True,exist_ok=True)
                for name in ['Mario','Luigi']:
                    model=Path('Model/Player')/(name+'.bcres')
                    new=build/'romfs'/model
                    new.parent.mkdir(parents=True,exist_ok=True)
                    new.write_bytes(gear.make((args.romfs/model).read_bytes()))
                flower=(args.romfs/'Model/Item/I_fireflower.bcres').read_bytes()
                for i,name in enumerate(items.ITEMS):
                    item=build/'romfs/Model/Item'/(name+'.bcres')
                    item.parent.mkdir(parents=True,exist_ok=True)
                    item.write_bytes(items.make(flower,args.wii_source,i))
                import ice_fx
                ptcl=build/'romfs/Effect/Common_Ctr.ptcl'
                ptcl.parent.mkdir(parents=True,exist_ok=True)
                ptcl.write_bytes(ice_fx.make((args.romfs/'Effect'/ptcl.name).read_bytes()))
                interface.write_bytes(hud.make((args.romfs/'Layout'/interface.name).read_bytes(),ui))
                icons=(args.romfs/'Layout/StockIcon.arc').read_bytes()
                (interface.parent/'StockIcon.arc').write_bytes(stock.make(icons,ui))
                (interface.parent/'MapSceneTop.arc').write_bytes(stock.map_icon((args.romfs/'Layout/MapSceneTop.arc').read_bytes(),icons,ui))
                bank.write_bytes(sound.make((args.romfs/'Sound'/bank.name).read_bytes(),args.wii_source/'Sound'))
            args.out.mkdir(parents=True,exist_ok=False)
            for name in HASHES: shutil.copyfile(build/name,args.out/name)
            if args.romfs:shutil.copytree(build/'romfs',args.out/'romfs')
            print('Private build written to',args.out)
if __name__=='__main__': run()
