#!/usr/bin/env python3
"""Check the feature graph, host simulations and optionally real generated routes."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
sys.dont_write_bytecode=True
from framework.graph import Catalog,conflicts,address,clash,safe
from framework.compiler import branch,target,finalize,verify
from framework import compiler
from unittest.mock import patch

class StageFiles(unittest.TestCase):
    def test_world_one_preserves_conditional_rescues(self):
        from framework.build import keep_world_one
        from framework.preview import check_stops,course_names
        with TemporaryDirectory() as tmp:
            root=Path(tmp)
            courses=root/'Course'
            courses.mkdir()
            for name in course_names(True)|{'H03-05.sarc','W02-01.sarc','F02-01.sarc','W01-42.sarc'}:
                (courses/name).write_bytes(name.encode())
            keep_world_one(courses,True)
            self.assertEqual({f.name for f in courses.iterdir()},course_names(True))
            self.assertEqual(sorted(f.name for f in courses.glob('F*')),
                             [f'F01-0{j}.sarc' for j in (1,2,3,5,6)])
            (courses/'F01-03.sarc').unlink()
            with self.assertRaisesRegex(ValueError,'F01-03'):
                keep_world_one(courses,True)
            keep_world_one(courses,False)
            self.assertEqual(len(list(courses.iterdir())),19)
            self.assertEqual({f.name for f in courses.iterdir()},course_names(False))
            stops=root/'GuestStops.inc'
            stops.write_text(''.join(f'    {{0x{key:04x},0,8,16}},\\n' for key in (257,258,259,261,262,0x201)))
            check_stops(stops)
            stops.write_text(stops.read_text().replace('0x0103','0x0104'))
            with self.assertRaisesRegex(ValueError,'Toad requests'):
                check_stops(stops)

    def test_world_one_rejects_old_pack_even_with_matching_hashes(self):
        plan=Catalog().plan('world-one')
        with TemporaryDirectory() as tmp:
            root=Path(tmp)
            folder=root/'romfs/Course'
            folder.mkdir(parents=True)
            from framework.preview import course_names
            for name in course_names(False):
                (folder/name).write_bytes(name.encode())
            report=plan.report()
            report.update(enabled=['world-one','friends'],hooks={},hook_details={},
                          sha256={str(f.relative_to(root)):compiler.digest(f) for f in folder.iterdir()})
            (root/'build.json').write_text(json.dumps(report))
            with self.assertRaisesRegex(ValueError,'F01-01'):
                verify(root)

    def test_world_one_asset_scope(self):
        from framework.preview import later_world_asset,trim_assets
        for f in ['Layout/WiiWorld09.arc','Layout/WiiLuigi02.arc','Demo/Actor/W7.bin',
                  'Demo/Tide/R5.bin','Demo/Map/W6.bin','Sound/Twin/S19.bcstm','Sound/Twin/C33.bcstm']:
            self.assertTrue(later_world_asset(f),f)
        for f in ['Layout/WiiWorld01.arc','Demo/Map/W1.bin','Demo/Avatar/L4.bin','Demo/Actor/B1.bin',
                  'Sound/Twin/C32.bcstm','Sound/Twin/A07.bcstm','Sound/Twin/C4B.bcstm']:
            self.assertFalse(later_world_asset(f),f)
        with TemporaryDirectory() as tmp:
            root=Path(tmp)
            for folder in ('Unit','Course'):(root/folder).mkdir()
            for name in ('M_WC12','S1_WC10','M_WC32','Unrelated'):
                (root/'Unit'/(name+'.sarc')).write_bytes(b'pack')
            (root/'Course/W01-01.sarc').write_bytes(b'M_WC12')
            rescue=root/'Course/F01-01.sarc'
            rescue.write_bytes(b'S1_WC10')
            trim_assets(root)
            self.assertEqual({p.stem for p in (root/'Unit').iterdir()},{'M_WC12','S1_WC10','Unrelated'})
            rescue.write_bytes(b'S2_WC59')
            with self.assertRaisesRegex(ValueError,'S2_WC59'):trim_assets(root)

    def test_copy_independence(self):
        with TemporaryDirectory() as tmp:
            src=Path(tmp)/'src'
            dst=Path(tmp)/'subdir'/'target'
            body=bytes(range(256))*1024
            src.write_bytes(body)
            compiler.sync(src,dst)
            self.assertEqual(dst.read_bytes(),body)
            self.assertFalse(src.samefile(dst))
            with dst.open('r+b') as f:
                f.seek(4096)
                f.write(b'test')
            self.assertEqual(src.read_bytes(),body)
            with self.assertRaisesRegex(ValueError,'Two build steps'):
                compiler.sync(src,dst)
            self.assertEqual(dst.read_bytes()[4096:4100],b'test')

    def test_portable_copy_and_conflicts(self):
        with TemporaryDirectory() as tmp:
            src=Path(tmp)/'source'
            dst=Path(tmp)/'dest'
            with self.assertRaisesRegex(ValueError,'Missing input'):
                compiler.sync(src,dst)
            src.write_bytes(b'x'*131072)
            with patch.object(compiler,'_clone',return_value=-1) as clone:
                compiler.sync(src,dst)
                clone.assert_called_once()
            self.assertEqual(src.read_bytes(),dst.read_bytes())
            dst.unlink()
            with patch.object(compiler,'_clone',None):
                compiler.sync(src,dst)
            self.assertEqual(src.read_bytes(),dst.read_bytes())
            dst.unlink()
            try:
                dst.symlink_to(Path(tmp)/'absent')
            except OSError:
                self.skipTest('No symbolic links on this platform')
            with self.assertRaisesRegex(ValueError,'Two build steps'):
                compiler.sync(src,dst)
            self.assertFalse(dst.exists())
            self.assertTrue(dst.is_symlink())

    def test_small_and_linked_inputs(self):
        with TemporaryDirectory() as tmp:
            src=Path(tmp)/'src'
            dst=Path(tmp)/'file'
            src.write_bytes(b'small')
            with patch.object(compiler,'_clone',side_effect=AssertionError('small input')):
                compiler.sync(src,dst)
            self.assertEqual(dst.read_bytes(),b'small')
            src.write_bytes(b'x'*131072)
            link=Path(tmp)/'link'
            try:
                link.symlink_to(src)
            except OSError:
                self.skipTest('No symbolic links on this platform')
            with patch.object(compiler,'_clone',side_effect=AssertionError('symlink')):
                compiler.sync(link,Path(tmp)/'copy')
            self.assertFalse((Path(tmp)/'copy').is_symlink())
            self.assertEqual((Path(tmp)/'copy').read_bytes(),src.read_bytes())

class Recipes(unittest.TestCase):
    def setUp(self):
        self.c=Catalog()

    def test_presets_and_single_features(self):
        for name in self.c.presets:
            with self.subTest(preset=name):
                self.c.plan(name)
        for name in self.c.features:
            with self.subTest(feature=name):
                if name=='starting-items':
                    with self.assertRaises(ValueError):self.c.plan(only=[name])
                    continue
                result=self.c.plan(only=[name])
                self.assertIn(name,result)
                for k in result.selected:
                    for dep in self.c.features[k]['requires']:
                        self.assertLess(result.selected.index(dep),result.selected.index(k))

    def test_canvas_sheets(self):
        from framework.sheets import stage_sheet,split_sheet
        from struct import unpack_from
        for name,symbol,cell,height in [('Staff','atlas',16,128),('Houses','atlas',32,128),
                                         ('Cast','partyAtlas',32,512)]:
            with self.subTest(name=name),TemporaryDirectory() as tmp:
                root=Path(tmp)
                source=root/'prepared.inc'
                # Include every possible byte, row breaks, a trailing comma and metadata.
                pixels=bytes(range(256))*height*2
                row=','.join(str(x) for x in range(256))+',\n'
                tag='alignas(128) static const unsigned char '+symbol+'[]={'
                raw='// head\n'+tag+'\n'+row*(height*2)+'};\n// tail\n'
                source.write_text(raw)
                header=stage_sheet(source,name,root/'work',root/'romfs')
                payload=(root/'romfs/Demo/Sheets'/(name+'.bin')).read_bytes()
                self.assertEqual(unpack_from('<4I',payload),(0x31544853,256,height,cell))
                self.assertEqual(payload[16:],pixels)
                self.assertEqual(source.read_text(),raw)
                self.assertEqual(header.read_text(),'// head\nstatic constexpr wchar_t '+symbol+
                                 '[]=L"rom:/Demo/Sheets/'+name+'.bin";\n// tail\n')
                for invalid in ('',tag+'0};',tag+'-1};',tag+'256};',raw+raw,raw[:-15]):
                    with self.assertRaises(ValueError):split_sheet(invalid,name)

    def test_sheet_ownership(self):
        for preset in self.c.presets:
            self.check_sheets(self.c.plan(preset))
        for mask in range(16):
            combo=[n for i,n in enumerate(('panels','blast','credits','companions')) if mask&(1<<i)]
            self.check_sheets(self.c.plan(only=combo or ['map']))

    def check_sheets(self,plan):
        for sheet,wanted in [('Houses','panels' in plan or 'blast' in plan),
                             ('Staff','credits' in plan),('Cast','companions' in plan)]:
            self.assertEqual('Demo/Sheets/'+sheet+'.bin' in plan.files,wanted,plan.choices)

    def test_default_build_stops_after_world_one(self):
        self.assertEqual(self.c.plan().selected,self.c.plan('world-one').selected)

    def test_any_item_is_menu_only(self):
        for preset in self.c.presets:
            with self.subTest(preset=preset):
                selected=self.c.plan(preset)
                self.assertNotIn('starting-items',selected)
        for name in ('world-one','dual','powers'):
            self.assertIn('picker',self.c.plan(name))
        for campaign in ('world-one','dual'):
            self.assertIn('blocks',self.c.plan(campaign))
        self.assertIn('starting-items',self.c.plan(only=['ice','starting-items']))
        self.assertNotIn('credits',self.c.plan('world-one'))
        self.assertNotIn('ending',self.c.plan('world-one'))

    def test_dependencies(self):
        a=self.c.plan(only=['propeller'])
        self.assertIn('suits',a)
        self.assertIn('starting-items',a)
        self.assertNotIn('map',a)
        self.assertNotIn('penguin',a)
        self.assertNotIn('ice',a)
        self.assertNotIn('starting-items',self.c.plan(only=['ice','picker']))
        self.assertNotIn('base',self.c.plan('native').inputs)
        self.assertNotIn('engine',self.c.plan('courses'))
        for bad in [{'only':['typo']},{'only':['map'],'without':['engine']},
                    {'only':['picker'],'preset':'spin'},{'only':['propeller'],'without':['starting-items']}]:
            with self.assertRaises(ValueError):self.c.plan(**bad)
        for name,dep in [('alpha','beta'),('beta','alpha')]:
            self.c.register(dict(id=name,description=name,requires=[dep]))
        with self.assertRaisesRegex(ValueError,'cycle'):self.c.plan(only=['alpha'])

    def test_moving_block_draw_hook(self):
        for feature in ('tower-blocks','pipes'):
            solo=self.c.plan(only=[feature])
            self.assertIn('objpol-draw',solo.selected)
            self.assertNotIn('pipes' if feature=='tower-blocks' else 'tower-blocks',solo.selected)
        both=self.c.plan(only=['tower-blocks','pipes'])
        self.assertEqual(len([h for h in both.hooks if int(str(h),0)==0x003dd584]),1)
        self.assertNotIn('objpol-draw',self.c.plan('powers').selected)

    def test_prepared_course_features(self):
        from course import profile_flags
        with TemporaryDirectory() as temp:
            p=Path(temp)
            plan=self.c.plan('dual')
            flags={'TWIN_'+k.upper().replace('-','_'):'1' for k in plan.selected}
            flags['NSMB_DUAL_BACKDROPS']='cache'
            with self.assertRaises(ValueError):
                profile_flags.check(p,plan.selected)
            (p/'course-options.json').write_bytes(profile_flags.generated(flags))
            profile_flags.check(p,plan.selected)
            profile_flags.check(p,set(plan.selected)-{'picker','spin'})
            for opt in profile_flags.FEATURES:
                self.assertIn(opt,plan)
                with self.subTest(feature=opt),self.assertRaises(ValueError):
                    profile_flags.check(p,set(plan.selected)-{opt})

    def test_no_duplicate_hook(self):
        a=self.c.plan('picker').report()
        b=self.c.plan('spin').report()
        self.assertTrue(conflicts(a,b))
        both=self.c.plan('native')
        self.assertEqual(set(both.hooks),set(a['hooks'])|set(b['hooks']))
        self.c.register(dict(id='duplicate',description='bad',hooks=['0x2637a8']))
        with self.assertRaisesRegex(ValueError,'both replace'):
            self.c.plan('picker',add=['duplicate'])
        self.c.register(dict(id='collision',description='bad',files=['lAyOuT/WiiBoard.arc']))
        with self.assertRaisesRegex(ValueError,'both change'):
            self.c.plan('dual',add=['collision'])

    def test_addon_is_passive_while_planning(self):
        example=ROOT/'examples/air-brake'
        c=Catalog([example])
        self.assertEqual(c.plan().selected,['engine','air-brake'])
        self.assertIn('air-brake',c.plan('dual'))
        with TemporaryDirectory() as tmp:
            ext=Path(tmp)
            def save(**data):
                payload=dict(id='demo',description='valid')
                payload.update(data)
                (ext/'module.json').write_text(json.dumps(payload))
            (ext/'Pad.hpp').write_text('#error "must not be compiled during planning"\n')
            save(header='Pad.hpp',requires=['engine'],callbacks={'tick':'demo::ready'})
            self.assertIn('demo',Catalog([ext]).plan())
            for bad in [dict(id='spin'),dict(files=['../unsafe']),dict(files=['Item/missing']),
                        dict(header='Pad.hpp'),dict(header='Pad.hpp',requires=['engine'],callbacks={'tick':'do()'}),
                        dict(id='trailing-'),dict(callbacks={'clear':'abc'}),dict(requires='engine')]:
                save(**bad)
                with self.assertRaises(ValueError):Catalog([ext])

    def test_original_virtual_targets(self):
        from types import SimpleNamespace
        for pc,owner,reg in [(0x3b83c4,'larry-clips',1),(0x3b95e8,'larry-blocks',1),(0x27c758,'mount',3)]:
            key=f'0x{pc:08x}'
            dest=pc+256
            plan=SimpleNamespace(hooks={key:owner})
            hooks={pc:('bl',dest)}
            def code(value):
                return bytes(pc-compiler.START)+value.to_bytes(4,'little')
            patched=code(branch(pc,dest,True))
            original=code(0xe12fff30|reg)
            report=compiler.audit(plan,hooks,patched,original)
            self.assertEqual(report[key]['original_target'],f'blx r{reg}')
            with self.assertRaisesRegex(ValueError,'Wrong base branch'):
                compiler.audit(plan,hooks,patched,code(0xe12fff32))
            plan.hooks[key]='unrelated'
            with self.assertRaisesRegex(ValueError,'Wrong base branch'):
                compiler.audit(plan,hooks,patched,original)

    def test_paths_and_branches(self):
        for x in ['../a','/a','a/../d','a//b','C:/unsafe',r'bad\folder','a/.','']:
            with self.assertRaises(ValueError):safe(x)
        for val in [0,0x56a400,-2,0x00100002]:
            with self.assertRaises(ValueError):address(val)
        self.assertTrue(clash('Layout/Wii*.arc','layout/wiiLuigi09.ARC'))
        self.assertFalse(clash('Course/*.sarc','Unit/*.sarc'))
        addresses=[0x100000,0x56a3fc,0x2f7ea4]
        for pc in addresses:
            for dest in addresses:
                for link in (True,False):
                    self.assertEqual(target(pc,branch(pc,dest,link)),dest)
            for dest in (pc+7,pc+(1<<25)+8,pc-(1<<25)):
                with self.assertRaises(ValueError):branch(pc,dest)

    def test_package_damage(self):
        plan=self.c.plan('courses')
        with TemporaryDirectory() as tmp:
            root=Path(tmp)
            file=root/'romfs/Course/W01-01.sarc'
            file.parent.mkdir(parents=True)
            file.write_bytes(b'example')
            finalize(plan,root,{},False)
            verify(root)
            file.write_bytes(b'changed')
            with self.assertRaisesRegex(ValueError,'Hash mismatch'):verify(root)
            file.unlink()
            with self.assertRaisesRegex(ValueError,'File list'):verify(root)

def synthetic(layout):
    """Make toy maps so the tests do not need Nintendo game data."""
    layout.mkdir()
    points=[];nodes=[];links=[];worlds=[]
    for w in range(1,10):
        start=len(nodes)
        first=len(links)
        ids=[0,1,2,24,38] if w<9 else list(range(9))
        for i,s in enumerate(ids):
            nodes.append([s,30+i*40,70+30*(i%2)])
            if not i:continue
            j=0 if w==9 else i-1
            links.append([ids[j],s,1,2,len(points)])
            points.extend([nodes[start+j][1:]+[0],nodes[start+i][1:]+[1]])
        worlds.append([start,len(ids),first,len(links)-first,400,240])
    def array(tag,name,rows):
        fields=','.join('{'+','.join(map(str,row))+'}' for row in rows)
        return f'static constexpr {tag} {name}[]={{'+fields+'};\n'
    routes=("""
struct Point { short x,y,mode; };
struct Stop { short id,x,y; };
struct Link { u8 from,to,gate,len; u16 path; };
struct Region { u16 start,count,link,nlinks,width,height; };
"""+array('Point','paths',points)+array('Stop','stops',nodes)+
            array('Link','links',links)+array('Region','regions',worlds))
    (layout/'Routes.hpp').write_text(routes)
    (layout/'EventPoints.hpp').write_text(
        array('Pixel','banners',[[30,40]]*9)+array('Pixel','waypoints',[[70,100],[110,70]])+
        array('Patrol','patrols',[[i+1,i%3,1,2,i,2,0] for i in range(5)]))

def host(work,headers,prepared=None):
    with TemporaryDirectory() as tmp:
        out=Path(tmp)
        layout=work/'layout' if work else out/'layout'
        if not work:synthetic(layout)
        if not all((layout/f).is_file() for f in ['Routes.hpp','EventPoints.hpp']):
            raise ValueError('Pass a --work directory that contains the generated route headers.')
        guest=work/'guests' if work and (work/'guests/GuestStops.inc').is_file() else out
        if guest==out:(out/'GuestStops.inc').write_text('{0x0101,0,32,32}, {0x0103,0,64,64},\n')
        ids=headers/'include' if headers else ROOT/'tests/doubles'
        if not (ids/'sound/SoundId.h').is_file():raise ValueError('Invalid headers directory')
        print('Sound identifiers from',ids,flush=True)
        inc=[layout,guest,ids,ROOT/'powerups/src']+[p for p in sorted((ROOT/'modules').iterdir()) if p.is_dir()]
        cxx=[os.environ.get('CXX','c++'),'-std=c++17','-O2']+['-I'+str(p) for p in inc]
        generated=(prepared or work)/'generated' if work else None
        if generated and (work/'arm/source/Entrance.hpp').is_file():
            from grassland_checks import check
            check(generated)
        houses=generated/'houses' if generated else None
        runtime_args={}
        sources=[*sorted((ROOT/'tests').glob('*.cpp')),*sorted((ROOT/'powerups/tests').glob('*.cpp'))]
        sources.append(ROOT/'course/switches/test_beat.cpp')
        sources.append(ROOT/'course/rotors/contact_host.cpp')
        sources.append(ROOT/'sprites/reef_star_test.cpp')
        sources.append(ROOT/'sprites/larry_floor_test.cpp')
        for mode in (0,1):
            unit=ROOT/'course/larry_shot_arena_test.cpp'
            binary=out/f'larry_shots_{mode}'
            subprocess.run([*cxx,f'-DTWIN_LARRY_BLOCKS={mode}',str(unit),'-o',str(binary)],check=True)
            subprocess.run([str(binary)],check=True)
        sources.append(ROOT/'sprites/sea_test.cpp')
        sources.append(ROOT/'sprites/sea_foam_test.cpp')
        sources.extend(ROOT/'course'/src for src in ('larry_test.cpp','larry_shell_test.cpp','larry_retreat_test.cpp','larry_castle_shell_test.cpp'))
        sources.append(ROOT/'scenery/coursebg/mist_test.cpp')
        sources.extend(ROOT/'sprites'/src for src in ('lava_test.cpp','remote_test.cpp','desert_test.cpp'))
        if work:
            # Read generated tables against a single set of source headers.
            # This also supports an older prepared build with its own copies.
            data=work/'arm/source'
            for table in ('WiiTracks.hpp','WiiLarryData.hpp'):
                if (data/table).is_file():
                    (out/table).write_bytes((data/table).read_bytes())
            cxx.append('-I'+str(out))
            if (data/'RewardTable.hpp').is_file():
                table=(data/'RewardTable.hpp').read_text()
                if 'TWIN_ORBIT_REWARDS' not in table or 'TWIN_ROULETTE_REWARDS' not in table:
                    raise ValueError('Stale reward table. Build with the current kit before testing.')
                (out/'RewardTable.hpp').write_text(table)
                sources.append(ROOT/'tiles/reward_host.cpp')
            models=generated/'rider_build'
            for trigger,test,assets in (
                ('WiiWakameData.hpp','wakame_test.cpp',['WiiWakame.bcres']),
                ('WiiWaterArtGame.hpp','water_test.cpp',['WiiReefHalf.bcres','WiiReefFull.bcres'])
            ):
                if not (data/trigger).is_file():continue
                args=[models/name for name in assets]
                if any(not arg.is_file() for arg in args):
                    raise ValueError('Missing prepared models. Pass the build cache with --prepared.')
                if trigger=='WiiWakameData.hpp':
                    (out/trigger).write_bytes((data/trigger).read_bytes())
                sources.append(ROOT/'sprites'/test)
                runtime_args[test]=list(map(str,args))
            if (data/'RingTable.hpp').is_file():
                (out/'RingTable.hpp').write_bytes((data/'RingTable.hpp').read_bytes())
                sources.append(ROOT/'course/rings/ring_host.cpp')
            if (work/'castle/rider_build/WiiLarryBlocksData.hpp').is_file():
                cxx.append('-I'+str(work/'castle/rider_build'))
                sources.append(ROOT/'sprites/larry_blocks_test.cpp')
                runtime_args['larry_blocks_test.cpp']=[str(work/'castle/rider_build')]
            if (out/'WiiLarryData.hpp').is_file():
                sources.append(ROOT/'course/larry_clips_test.cpp')
            for prefix,title in [('clamp','Clamp'),('cloud','Cloud'),('icicle','Icicle'),('ice_snake','IceSnake'),('floe','Floe'),('sign','Sign'),('bush','Bush'),('flora','Flora'),('rider_core','Rider'),('rider_goal','Rider'),('coin','Coin'),('bolt','Bolt'),('crystal','Crystal'),('beam','Beam')]:
                header='Wii'+title+'Data.hpp'
                folder=next((p for p in (work/'arm/source',generated/'rider_build') if (p/header).is_file()),None)
                if folder:
                    cxx.append('-I'+str(folder))
                    sources.append(ROOT/'sprites'/(prefix+'_test.cpp'))
        for source in sources:
            binary=out/source.stem
            print('Testing',source.name,flush=True)
            opts=['-DREAL_ROUTES'] if work else []
            if source.name=='Houses.cpp' and houses and (houses/'HouseData.hpp').is_file():
                data=(houses/'HouseData.hpp').read_text()
                if ' cards[' in data and ' rooms[' in data:
                    opts+=['-DREAL_HOUSES=1','-I'+str(houses)]
            subprocess.run([*cxx,*opts,str(source),'-o',str(binary)],check=True)
            subprocess.run([str(binary),*runtime_args.get(source.name,[])],check=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--work',type=Path,help='Use routes from a full local build.')
    p.add_argument('--prepared',type=Path,help='Same prepared cache as mod.py build, if separate from --work.')
    p.add_argument('--plan-only',action='store_true',help='Skip checks requiring a C++17 compiler.')
    p.add_argument('--headers',type=Path,help='Use the real SDK sound codes instead of test numbers.')
    args=p.parse_args()
    suite=unittest.defaultTestLoader.loadTestsFromTestCase(Recipes)
    suite.addTests(unittest.defaultTestLoader.loadTestsFromTestCase(StageFiles))
    suite.addTests(unittest.defaultTestLoader.discover(str(ROOT/'qa'),pattern='test_replay.py'))
    result=unittest.TextTestRunner(verbosity=2).run(suite)
    if not result.wasSuccessful():sys.exit(1)
    if not args.plan_only:host(args.work,args.headers,args.prepared)
