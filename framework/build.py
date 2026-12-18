"""Build in a private folder and only export an audited, complete tree."""
from contextlib import ExitStack
import os,re,subprocess,sys,tempfile
from pathlib import Path

from .sheets import stage_sheet
from .map_cache import check_map
from .preview import check_stops,require_courses,trim_assets
from .compiler import BASE,ORIGINAL,ROOT,require,digest,sync,compile_code,finalize

PIPELINE={
    'backdrops':('scenery/coursebg/backdrops.py',),
    'opening-view':('scenery/coursebg/opening.py',),
    'mist':('scenery/coursebg/mist_assets.py --all-courses',),
    'lava-jets':('sprites/lava_assets.py',),
    'pipes':('sprites/pipe_assets.py',),
    'tower-blocks':('sprites/tower_assets.py',),
    'geysers':('sprites/geyser_assets.py',),
    'flying-lifts':('sprites/flying_assets.py',),
    'water-balls':('sprites/bubble_assets.py',),
    'storm':('sprites/storm_assets.py',),
    'courses':('course/build.py','course/verify.py --full','tiles/tilepacks.py'),
    'rescue':('modules/rescue/assets.py',),
    'patrol-goomba':('sprites/patrol_assets.py',),
    'terrain':('sprites/terrain.py',),
    'map':('scenery/projection.py','scenery/render.py','scenery/variants.py',
           'scenery/player/atlas.py','scenery/player/atlas.py --actor Luigi','scenery/events.py'),
    'cinema':('modules/cinema/title.py',),
    'opening':('modules/cinema/film.py --scene Opening',),
    'ending':('modules/cinema/film.py --scene Ending Epilogue',),
    'hero-motion':('scenery/player/hero.py',),
    'avatars':('modules/avatars/portraits.py',),
    'map-motion':('scenery/mapchips/props.py',),
    'map-action':('scenery/action/action.py',),
    'map-action-detail':('modules/map-action-detail/detail.py',),
    'climb':('scenery/climb/climb_art.py',),
    'map-audio':('scenery/friends/map_surfaces.py',),
    'friends':('scenery/friends/friends_art.py',),
    'companions':('scenery/companions/companions.py',),
    'switch-events':('scenery/press/press_art.py',),
    'vine-events':('scenery/vines/vine_art.py',),
    'route-events':('scenery/routes/route_art.py',),
    'map-growth':('scenery/growth/growth_art.py',),
    'landscapes':('modules/landscapes/detail.py',),
    'scenery-motion':('modules/scenery-motion/surface.py',),
    'exclusives':('course/bosses/build.py',),
    'mount':('sprites/rider_assets.py','sprites/rider_audio.py'),
    'music':('music/music.py',),
}
ENV={
    'gold':'NSMB2_GOLD','headers':'NSMB2_HEADERS','romfs':'NSMB2_ROMFS',
    'base':'NSMB_POWER_INPUT','stage':'NSMBW_STAGE','object':'NSMBW_OBJECT',
    'maps':'NSMBW_WORLD_MAP','rsar':'NSMBW_SOUND','streams':'NSMBW_SOUND_DIR',
    'movie':'NSMBW_MOVIE','title':'NSMBW_TITLE_DIR','effects':'NSMBW_EFFECT','env':'NSMBW_ENV'
}
WII={'stage':'Stage','object':'Object','maps':'WorldMap','rsar':'Sound/wii_mj2d_sound.brsar','streams':'Sound',
     'movie':'MovieDemo','title':'US/Layout','effects':'Effect','env':'Env'}

def absolute(p):return Path(p).expanduser().resolve()
def paths(a,plan):
    values={}
    for key in plan.inputs:
        require(key in ENV,f'Unsupported input {key}')
        value=getattr(a,key,None)
        if a.wii and key in WII:value=a.wii/WII[key]
        value=value or os.environ.get(ENV[key])
        if key in ('effects','env') and not value:
            root=getattr(a,'object',None) or os.environ.get('NSMBW_OBJECT')
            if root:value=Path(root).parent/WII[key]
        require(value,'Specify '+('--wii' if key in WII else '--'+key)+' or '+ENV[key])
        path=absolute(value)
        require(path.is_file() if key=='rsar' else path.is_dir(),f'Missing {key} at {path}')
        values[key]=path
    if 'gold' in values:
        for f in ('code.bin','exheader.bin'):
            require(digest(values['gold']/f)==ORIGINAL[f]['base'],f'{f} must be the original USA Gold file')
    return values

def settings(a,plan,catalog,inputs,work):
    cache=absolute(a.prepared) if a.prepared else work/'generated'
    if a.prepared:
        if (cache/'generated').is_dir():cache=cache/'generated'
        require(cache.is_dir(),'No prepared files at '+str(cache))
    else:cache.mkdir()
    env=os.environ.copy()
    for n in catalog.features:
        env['TWIN_'+n.upper().replace('-','_')]=str(int(n in plan))
    env.update({ENV[k]:str(v) for k,v in inputs.items()})
    env.update(NSMB2_POWERUPS=str(BASE),NSMB_DUAL_OUT=str(cache),TWIN_UI_CACHE=str(work/'layout'),
               TWIN_ART=str(work/'art/ui'),TWIN_ANY=str(int('picker' in plan)),
               PYTHONDONTWRITEBYTECODE='1')
    env['TWIN_MAP_PROPS']=str(int('map-motion' in plan))
    env.pop('NSMB_DUAL_BACKDROPS',None)
    if 'backdrops' in plan:
        env['NSMB_DUAL_BACKDROPS']=str(cache/'scenery/coursebg/romfs/Model/Distant_View')
    return env,cache

def run(env,script,*args):
    program,*flags=script.split()
    print('Generating',script,flush=True)
    subprocess.run([sys.executable,'-B',str(ROOT/program),*flags,*map(str,args)],cwd=ROOT,env=env,check=True)

def write(loc,data):
    require(not loc.exists(),'Duplicate destination '+str(loc))
    loc.parent.mkdir(parents=True,exist_ok=True)
    loc.write_bytes(data)

def cue_package(plan):
    return ('cues'+('-map' if 'map-audio' in plan else '')+('-ride' if 'mount' in plan else '')+
            ('-larry' if 'larry-retreat' in plan else '')+('-castle' if 'larry-blocks' in plan else ''))

def power_data(inputs,plan,work,rom,cache,env):
    sys.path.insert(0,str(BASE/'tools'))
    generated=[]
    def retail(name):
        f=inputs['romfs']/name
        info=next((v for v in ORIGINAL.values() if v.get('original')==name),None)
        require(info and digest(f)==info['base'],f'Check original USA Gold file {name}')
        return f.read_bytes()
    ui=work/'art/ui'
    if 'suits' in plan:
        import artwork,gear,ice_fx,items,motion,sound,stock,wind
        base=inputs['base']
        require((base/'Animations').is_dir(),'Prepare --base with powerups/tools/wii_inputs.py')
        ui=artwork.render(work/'art',base/'Inventory')
        generated.append(ui.parent/'src/FrostAtlas.hpp')
        for lib,name in [(motion,'Tracks'),(wind,'Wind'),(items,'Items'),(gear,'Meshes')]:
            file=ui.parent/'src'/('Wii'+name+'.hpp')
            lib.write(file,base)
            generated.append(file)
        for player in ('Mario','Luigi'):
            model='Model/Player/'+player+'.bcres'
            write(rom/model,gear.make(retail(model)))
        flower=retail('Model/Item/I_fireflower.bcres')
        if 'roulette' in plan:
            from modules.roulette import wheel_ice
            write(rom/'Model/Item/WheelIce.bcres',wheel_ice.make(flower))
        for i,name in enumerate(items.ITEMS):
            write(rom/'Model/Item'/(name+'.bcres'),items.make(flower,base,i))
        fx='Effect/Common_Ctr.ptcl'
        write(rom/fx,ice_fx.make(retail(fx)))
        slot='Layout/StockIcon.arc'
        world='Layout/MapSceneTop.arc'
        icons=retail(slot)
        write(rom/slot,stock.make(icons,ui))
        write(rom/world,stock.map_icon(retail(world),icons,ui))
        bank='Sound/BigRedSound.bcsar'
        if 'mount' in plan:
            rider=cache/'rider_build'
            if 'ambient' not in plan:sync(rider/'BigRedSound.bcsar',rom/bank)
            for name in ('WiiYoshi.bcres','WiiBerry.bcres','WiiPrize.bcres'):
                sync(rider/name,rom/'Model/Item'/name)
            for name in ('WiiRider.hpp','WiiRiderPose.hpp','WiiRiderModel.hpp','WiiRiderGame.hpp','WiiRiderGoal.hpp',
                         'WiiFruit.hpp','WiiFruitGame.hpp'):generated.append(ROOT/'sprites'/name)
            for name in ('WiiRiderData.hpp','WiiRiderSounds.hpp','WiiFruitData.hpp'):generated.append(rider/name)
        elif 'ambient' not in plan:
            write(rom/bank,sound.make(retail(bank),base/'Sound'))
        if 'ambient' in plan:
            package=cache/cue_package(plan)
            sync(package/'BigRedSound.bcsar',rom/bank)
            generated.append(package/'WiiAmbientSounds.hpp')
    if 'picker' in plan:
        import hud
        if not all(n in plan for n in ['ice','penguin','propeller']):
            ui=work/'partial'
            ui.mkdir()
            subprocess.run(['node',str(ROOT/'modules/picker/native.cjs')],cwd=ui,env=env,check=True)
        meter='Layout/PlaySceneInfoMeter.arc'
        write(rom/meter,hud.make(retail(meter),ui,hidden='grassland' in plan))
    return generated

def courses(cache,rom,slot,plan):
    from course import profile_flags
    src=cache/'course'
    profile_flags.check(src,plan.selected)
    dst=rom/'Course'
    if slot:
        sync(src/(slot+'.sarc'),dst/'1-1.sarc')
    else:
        stages=sorted(src.glob('[0-9][0-9]-[0-9][0-9].sarc'))
        require(len(stages)==147,'Expected 147 stage files')
        for f in stages:
            name='W'+f.name
            w,s=map(int,f.stem.split('-'))
            if 'rescue' in plan and s in (33,34,35):f=cache/'rescue'/name
            if 'panels' in plan and (s==27 or (s==29 and w in (1,3,5))):f=cache/'houses'/name
            if 'blast' in plan and s==26:f=cache/'houses'/name
            if 'credits' in plan and (w,s)==(1,42):f=cache/'credits'/name
            sync(f,dst/name)
        for alternate in ('X03-04.sarc','X03-05.sarc'):sync(src/alternate,dst/alternate)
        require((src/'X07-24.sarc').is_file()==('sky-gate' in plan),
                'The prepared courses use a different upper castle entrance option.')
        if 'sky-gate' in plan:sync(src/'X07-24.sarc',dst/'X07-24.sarc')
    packs=sorted((cache/'tiles/trial/romfs/Unit').glob('*_WC*.sarc'))
    require(len(packs)==62,'Expected 62 tile sets')
    for f in packs:sync(f,rom/'Unit'/f.name)

def keep_world_one(folder,friends=False):
    # This is the private, disposable staging directory created in build().
    # A partially prepared or mislabeled pack should fail before deployment.
    members={f.name:f for f in folder.iterdir()}
    allowed=require_courses(members,friends,exact=False)
    for name,path in members.items():
        if name not in allowed:
            require(path.is_file() and path.suffix=='.sarc','Unexpected course directory entry')
            path.unlink()

def emit(a,plan,catalog,inputs,work,out):
    env,cache=settings(a,plan,catalog,inputs,work)
    if not a.prepared:
        for name,scripts in PIPELINE.items():
            if name in plan:
                for script in scripts:run(env,script)
        if 'panels' in plan or 'blast' in plan:run(env,'modules/houses/assets.py')
        if 'credits' in plan:run(env,'modules/credits/assets.py')
        if 'ambient' in plan:
            builder='scenery/friends/map_audio.py' if 'map-audio' in plan else 'sprites/ambient_audio.py'
            flags=[] if 'mount' in plan else ['--no-mount']
            run(env,builder,*flags,'--output',cache/cue_package(plan))
    check_map(cache,plan)
    rom=out/'romfs'
    generated=power_data(inputs,plan,work,rom,cache,env)
    if 'courses' in plan:courses(cache,rom,a.slot,plan)
    if 'rail-blocks' in plan:
        generated.append(ROOT/'sprites/WiiRailBlocks.hpp')
    if 'ring-prizes' in plan:
        header=work/'rings/RingTable.hpp'
        run(env,'course/rings/generate.py','--header',header,'--courses',rom/'Course')
        generated.extend((ROOT/'course/rings/RingPrizes.hpp',header))
    if 'secrets' in plan:
        generated.extend(ROOT/'course/secrets'/h for h in ('Secrets.hpp','SurfaceRuns.hpp'))
        if 'tile-variants' in plan:generated.append(cache/'tiles/trial/SurfaceNames.hpp')
    if 'switch-beat' in plan:generated.append(ROOT/'course/switches/SwitchBeat.hpp')
    if 'rotors' in plan:
        header=work/'rotors/RotorAssets.hpp'
        run(env,'course/rotors/build.py','--out',rom/'Model/Item','--header',header)
        generated.extend((ROOT/'course/rotors/Rotors.hpp',header))
        generated.append(ROOT/'course/rotors/DeckContact.hpp')
    if 'guide-rails' in plan:
        run(env,'sprites/guide_assets.py',rom)
        generated.extend((ROOT/'sprites/WiiGuide.hpp',cache/'rider_build/WiiGuideData.hpp'))
    if any(n in plan for n in ('tilt-platforms','pow-blocks','guide-rails')):
        generated.append(ROOT/'sprites/WiiProp.hpp')
        for feature,title in (('tilt-platforms','Tilt'),('pow-blocks','Pow')):
            if feature in plan:
                run(env,'sprites/prop_assets.py',title.lower(),rom)
                generated.extend([ROOT/'sprites'/('Wii'+title+suffix+'.hpp') for suffix in ('','Game')])
                generated.append(cache/'rider_build'/('Wii'+title+'Data.hpp'))
    if 'remote-lifts' in plan:
        generated.extend(ROOT/'sprites'/name for name in ('WiiRemote.hpp','WiiRemoteGame.hpp'))
    if 'lava-jets' in plan:
        run(env,'sprites/lava_assets.py',rom)
        generated.extend(ROOT/'sprites'/name for name in ('WiiLavaJet.hpp','WiiLavaJetGame.hpp'))
        generated.append(cache/'rider_build/WiiLavaJetData.hpp')
    if 'blasters' in plan:
        run(env,'sprites/blaster_install.py',rom)
        generated.append(ROOT/'sprites/WiiBlasterGame.hpp')
    if 'objpol-draw' in plan:generated.append(ROOT/'sprites/ObjPolDraw.hpp')
    if 'tower-blocks' in plan:
        folder=cache/'rider_build'
        generated.extend((ROOT/'sprites/WiiTowerBlocks.hpp',folder/'WiiTowerData.hpp'))
        for file in sorted(folder.glob('WiiTower*.bcres')):
            sync(file,rom/'Model/Item'/file.name)
    if 'pipes' in plan:
        run(env,'sprites/pipe_assets.py',rom)
        generated.extend(ROOT/'sprites'/name for name in ('WiiPipe.hpp','WiiPipeGame.hpp'))
        generated.append(cache/'rider_build/WiiPipeData.hpp')
    if 'thaw' in plan:
        run(env,'sprites/thaw_assets.py',rom)
        generated.extend(ROOT/'sprites'/f for f in ('WiiThaw.hpp','WiiThawGame.hpp'))
    if 'credits' in plan:
        generated.append(stage_sheet(cache/'credits/CreditData.hpp','Staff',work,rom))
        sync(cache/'credits/Credits.bcstm',rom/'Sound/TwinStory/Credits.bcstm')
    if 'panels' in plan or 'blast' in plan:
        generated.append(stage_sheet(cache/'houses/HouseData.hpp','Houses',work,rom))
    if 'courses' in plan:
        import csv
        with (cache/'course/backgrounds.csv').open() as stream:
            scenes={row['native'] for row in csv.DictReader(stream)}
        files=sorted((cache/'scenery/coursebg/romfs/Model/Distant_View').glob('dv_W*.bcres'))
        used=[file for file in files if file.stem[3:] in scenes]
        require(bool(used)==('backdrops' in plan),'The cached courses use a different backdrop selection. Use fresh inputs.')
        for file in used:sync(file,rom/'Model/Distant_View'/file.name)
    if 'blast' in plan:
        for key in ['HouseOrb1','HouseOrb2','HouseOrb3','HouseOrb4','HouseCradle','HouseTube','HouseBadge']:
            name=key+'.bcres'
            sync(cache/'houses'/name,rom/'Model/Item'/name)
    if 'exclusives' in plan:
        generated.extend((ROOT/'course/bosses/Core.hpp',ROOT/'course/bosses/Bosses.hpp',cache/'BossAssets.hpp'))
        bodies=sorted((cache/'romfs/Model/Item').glob('TwinBoss*.bcres'))
        require(len(bodies)==6,'Incomplete collection of exclusive boss models.')
        for file in bodies:sync(file,rom/'Model/Item'/file.name)
    if any(n in plan for n in ('rescue','mount','geysers','blast','exclusives','flying-lifts','objpol-draw','lava-jets','tilt-platforms','pow-blocks','cloud-blocks','palms','pokey','clampy','guide-rails','rotors','larry-blocks','pipe-hills','rolling-hills','icicles','ice-snake','floes','beams','signs','bushes','wakame')):generated.append(ROOT/'sprites/WiiItem.hpp')
    if 'map-arrival' in plan:
        generated.extend(ROOT/'scenery/arrival'/n for n in ('Arrival.hpp','ArrivalDraw.hpp'))
    if 'transit' in plan:
        generated.extend(ROOT/'scenery/transit'/n for n in ('Transit.hpp','Overpass.hpp'))
    if 'avatars' in plan:
        for who in ('M','L'):
            for i in range(6):sync(cache/'scenery/avatars'/f'{who}{i}.bin',rom/'Demo/Avatar'/f'{who}{i}.bin')
    if 'map-action-detail' in plan:
        for i in range(1,9):sync(cache/'scenery/actor'/f'W{i}.bin',rom/'Demo/Actor'/f'W{i}.bin')
    if 'grassland' in plan:
        for page in ('G1.bin','B1.bin'):sync(cache/'scenery/routes'/page,rom/'Demo/Actor'/page)
    if 'scenery-motion' in plan:
        for i in range(1,10):sync(cache/'scenery/surface'/f'R{i}.bin',rom/'Demo/Tide'/f'R{i}.bin')
    if 'landscapes' in plan:
        for i in range(1,10):sync(cache/'scenery/landscape'/f'W{i}.bin',rom/'Demo/Map'/f'W{i}.bin')
    if 'map-audio' in plan:
        generated.extend((ROOT/'scenery/friends/MapSound.hpp',cache/'scenery/friends/MapSurfaces.inc'))
    if 'friends' in plan:
        guests=work/'guests'
        run(env,'modules/friends/visits.py',rom,guests)
        generated.extend((ROOT/'scenery/friends/FriendMap.hpp',ROOT/'scenery/friends/FriendIntro.hpp',cache/'scenery/friends/FriendsData.inc',
                          guests/'GuestStops.inc',guests/'GuestPoses.inc'))
    if 'companions' in plan:
        generated.append(stage_sheet(cache/'scenery/companions/Cast.inc','Cast',work,rom))
    if 'climb' in plan:
        generated.extend((ROOT/'scenery/climb/Climb.hpp',cache/'scenery/climb/ClimbData.inc'))
    if 'hero-motion' in plan:
        generated.extend((ROOT/'scenery/player/HeroMotion.hpp',cache/'scenery/hero/HeroData.inc'))
    if 'map' in plan:
        generated.append(ROOT/'scenery/growth/CompactGlyph.hpp')
    for feature,names in [('opening',('Opening',)),('ending',('Ending','Epilogue'))]:
        if feature in plan:
            for story in names:
                sync(cache/'opening'/(story+'.bin'),rom/'Demo'/(story+'.bin'))
                sync(cache/'opening'/(story+'.bcstm'),rom/'Sound/TwinStory'/(story+'.bcstm'))
    if 'switch-events' in plan:
        generated.extend((ROOT/'scenery/press/SwitchPress.hpp',cache/'scenery/press/SwitchData.inc'))
    if 'vine-events' in plan:
        generated.extend(ROOT/'scenery/vines'/n for n in ('VineRoutes.hpp','VineEvents.hpp'))
        generated.extend(cache/'scenery/vines'/n for n in ('VinePaths.inc','VineData.inc'))
    if 'map-growth' in plan:
        generated.extend((ROOT/'scenery/growth/MapGrowth.hpp',cache/'scenery/growth/GrowthData.inc'))
    if 'route-events' in plan:
        generated.extend((ROOT/'scenery/routes/RouteEvents.hpp',cache/'scenery/routes/RouteData.inc'))
    if 'towers' in plan:generated.append(ROOT/'course/Tower.hpp')
    if 'larry-retreat' in plan:generated.append(ROOT/'course/WiiLarryRetreat.hpp')
    if 'larry-clips' in plan:
        if 'suits' not in plan:
            generated.extend(BASE/'src'/name for name in ('PoseTrack.hpp','JointFrame.hpp'))
        header=work/'larry/WiiLarryData.hpp'
        run(env,'course/larry_clips.py',header)
        generated.extend((ROOT/'course/WiiLarryClips.hpp',header))
    if 'larry-shots' in plan:generated.append(ROOT/'course/WiiLarryShots.hpp')
    if 'larry-shell' in plan:generated.append(ROOT/'course/WiiLarryShell.hpp')
    if 'larry-blocks' in plan:
        local=dict(env,NSMB_DUAL_OUT=str(work/'castle'))
        run(local,'sprites/larry_blocks.py')
        run(local,'course/bosses/castle.py')
        art=work/'castle/castle'
        generated.extend((ROOT/'sprites/WiiLarryGate.hpp',ROOT/'sprites/WiiLarryJump.hpp',art/'CastleArt.hpp'))
        for part in ('WiiCastleMage','WiiCastleBroom'):
            sync(art/(part+'.bcres'),rom/'Model/Item'/(part+'.bcres'))
        folder=work/'castle/rider_build'
        generated.extend((ROOT/'sprites/WiiLarryBlocks.hpp', ROOT/'sprites/WiiLarryFloor.hpp',
                          folder/'WiiLarryBlocksData.hpp', ROOT/'course/CastleAudio.hpp',
                          ROOT/'course/CastleLarry.hpp'))
        for part in ('WiiLarryBlockM','WiiLarryBlockL'):
            sync(folder/(part+'.bcres'),rom/'Model/Item'/(part+'.bcres'))
    if 'flying-lifts' in plan:
        generated.extend(ROOT/'sprites'/name for name in ('WiiFlying.hpp','WiiFlyingGame.hpp'))
        generated.append(cache/'rider_build/WiiFlyingData.hpp')
        for k in ('WiiWing','WiiHeavy','WiiRay'):
            sync(cache/'rider_build'/(k+'.bcres'),rom/'Model/Item'/(k+'.bcres'))
    if 'water-balls' in plan:
        generated.extend(ROOT/'sprites'/f for f in ('WiiBubble.hpp','WiiBubbleGame.hpp'))
        generated.append(cache/'rider_build/WiiBubbleData.hpp')
    if 'storm' in plan:
        generated.extend(ROOT/'sprites'/f for f in ('WiiStorm.hpp','WiiStormGame.hpp'))
        generated.append(cache/'rider_build/WiiStormData.hpp')
    if 'geysers' in plan:
        generated.extend(ROOT/'sprites'/f for f in ('WiiGeyser.hpp','WiiGeyserGame.hpp'))
        generated.append(cache/'rider_build/WiiGeyserData.hpp')
        sync(cache/'rider_build/WiiSand.bcres',rom/'Model/Item/WiiSand.bcres')
    if 'patrol-goomba' in plan:
        generated.extend(ROOT/'sprites'/f'PatrolGoomba{k}.hpp' for k in ('','Game','Art'))
        generated.append(cache/'rider_build/PatrolGoombaData.hpp')
        for k in 'ABCD':
            name=f'WiiMarch{k}.bcres'
            sync(cache/'rider_build'/name,rom/'Model/Item'/name)
    if 'rescue' in plan:
        generated.append(cache/'rescue/RescueData.hpp')
        for k in ('Top','Box','Orb','Prize','Toad'):
            name='Rescue'+k+'.bcres'
            sync(cache/'rescue'/name,rom/'Model/Item'/name)
    if 'backdrops' in plan:generated.append(ROOT/'scenery/coursebg/Weather.hpp')
    if 'opening-view' in plan:
        folder=cache/'scenery/coursebg/romfs/Model/Distant_View'
        aliases={'WDeep','WVein','WStart_Castle','WEntry','WPlain','WField','WCloud','WStone',
                 'WShore','WIslet','WReefs','WAtoll','WSky','WAir','WSix','WCastleFire','WBrickCourt','WKeep'}
        if 'towers' in plan:aliases.add('WStoneCourt')
        require(aliases.issubset(scenes),'Missing World 1 camera aliases')
        for alias in sorted(aliases):
            require((rom/'Model/Distant_View'/('dv_'+alias+'.bcres')).is_file(),'Missing World 1 model '+alias)
        sync(folder/'dv_WClear.bctex',rom/'Model/Distant_View/dv_WClear.bctex')
        generated.append(ROOT/'scenery/coursebg/WiiOpeningView.hpp')
    if 'mist' in plan:
        generated.extend((ROOT/'scenery/coursebg/WiiMist.hpp',ROOT/'scenery/coursebg/WiiMistGame.hpp',
                          cache/'scenery/coursebg/WiiMistData.hpp'))
    if 'map' in plan:
        run(env,'select/build.py',rom/'Layout')
        for name in ('Routes.hpp','EventPoints.hpp'):generated.append(work/'layout'/name)
    if 'terrain' in plan:
        # Fallback floors carry the player only when their real wheels are
        # disabled. Old prepared bundles may still contain both. Recompute
        # the small table locally using the same flags as the course actors.
        floor=cache
        if a.prepared:
            floor=work/'terrain'
            run(dict(env,NSMB_DUAL_OUT=str(floor)),'sprites/terrain.py')
        generated.extend([ROOT/'sprites/WiiTerrain.hpp',floor/'WiiSlopes.hpp'])
    if 'blocks' in plan:
        # This small header depends on the exact native block geometry and
        # launch paths. Never trust a reward table from an older converter.
        target=work/'rewards'
        run(env,'tiles/rewards.py','--output',target)
        header=target/'RewardTable.hpp'
        table=header.read_text()
        require(all(flag in table for flag in ('TWIN_ORBIT_REWARDS','TWIN_ROULETTE_REWARDS')),
                'Missing orbit or roulette sections in the block table')
        generated.append(header)
    if 'lift-dispatch' in plan:generated.append(ROOT/'sprites/WiiLiftDispatch.hpp')
    for feature,kind,stem in (('palms','Palm','WiiYashi'),('pokey','Pokey','WiiSanbo')):
        if feature in plan:
            folder=cache/'rider_build'
            run(env,'sprites/desert_assets.py',folder,'--only',feature)
            generated.extend(ROOT/'sprites'/('Wii'+kind+suffix+'.hpp') for suffix in ('','Game'))
            generated.append(folder/('Wii'+kind+'Data.hpp'))
            meshes=sorted(folder.glob(stem+'*.bcres'))
            require(len(meshes)==4,'Expected four models for '+feature)
            for mesh in meshes:sync(mesh,rom/'Model/Item'/mesh.name)
    if 'rolling-hills' in plan or 'coin-motion' in plan:
        run(env,'sprites/coin_assets.py')
        generated.extend((ROOT/'sprites/WiiCoin.hpp',cache/'rider_build/WiiCoinData.hpp'))
    if 'coin-motion' in plan:generated.append(ROOT/'sprites/WiiCoinGame.hpp')
    if 'crystal-pow' in plan:generated.extend(ROOT/'sprites'/h for h in ('WiiCrystalCoin.hpp','WiiCrystalPow.hpp'))
    if 'floes' in plan or 'ice-snake' in plan:
        generated.append(ROOT/'sprites/WiiIceSolid.hpp')
    for feature,code,asset,prefix,total,headers in (
          ('beams','beam','Beam','WiiBeam',2,('WiiBeam','WiiBeamGame')),
          ('crystals','crystal','Crystal','WiiCrystal',4,('WiiCrystal','WiiCrystalGame')),
          ('caps','cap','Cap','WiiCap',3,('WiiCaps','WiiCapsGame')),
          ('bolt-mushrooms','bolt','Bolt','WiiBolt',3,('WiiBolt','WiiBoltGame')),
          ('wakame','wakame','Wakame','WiiWakame',1,('WiiWakame','WiiWakameGame')),
          ('bushes','bush','Bush','WiiShrub',14,('WiiBush','WiiBushGame')),
          ('signs','sign','Sign','WiiArrowPost',8,('WiiSign','WiiSignGame')),
          ('rolling-hills','hill','Hill','WiiHill',11,('WiiWheel','WiiHillGame')),
          ('pipe-hills','burrow','Burrow','WiiBurrow',9,('WiiBurrow','WiiBurrowGame')),
          ('floes','floe','Floe','WiiFloe',7,('WiiFloe','WiiFloeGame')),
          ('ice-snake','ice_snake','IceSnake','WiiIceTrain',1,('WiiIceSnake','WiiIceSnakeGame')),
          ('icicles','icicle','Icicle','WiiIceSpire',6,('WiiIcicle','WiiIcicleBody','WiiIcicleFX','WiiIcicleGame'))):
        if feature not in plan:continue
        folder=cache/'rider_build'
        args=(folder,) if code in ('icicle','ice_snake') else ()
        run(env,'sprites/'+code+'_assets.py',*args)
        generated.extend(ROOT/'sprites'/(file+'.hpp') for file in headers)
        generated.append(folder/('Wii'+asset+'Data.hpp'))
        if feature=='caps':
            sync(folder/'SkyGarden.bin',rom/'Demo/Sheets/SkyGarden.bin')
        meshes=sorted(folder.glob(prefix+'*.bcres'))
        require(len(meshes)==total,'Wrong number of models for '+feature)
        for mesh in meshes:sync(mesh,rom/'Model/Item'/mesh.name)
    if 'sea-bubbles' in plan:
        run(env,'sprites/sea_foam_assets.py')
        generated.extend(ROOT/'sprites'/f for f in ('WiiSeaFoam.hpp','WiiSeaFoamGame.hpp'))
        generated.append(cache/'rider_build/WiiSeaFoamData.hpp')
    if 'reef-star' in plan:
        generated.extend(ROOT/'sprites'/f for f in ('WiiReefStar.hpp','WiiReefStarGame.hpp'))
    if 'sea-enemies' in plan:
        generated.extend(ROOT/'sprites'/f for f in ('WiiSea.hpp','WiiSeaGame.hpp'))
    if 'flora' in plan:
        run(env,'sprites/flora_assets.py')
        generated.extend(ROOT/'sprites'/f for f in ('WiiFlora.hpp','WiiFloraGame.hpp'))
        generated.append(cache/'rider_build/WiiFloraData.hpp')
        sync(cache/'rider_build/Meadow.bin',rom/'Demo/Sheets/Meadow.bin')
    if 'water-art' in plan:
        run(env,'sprites/water_assets.py')
        generated.append(ROOT/'sprites/WiiWaterArtGame.hpp')
        for name in ('WiiReefHalf.bcres','WiiReefFull.bcres'):
            sync(cache/'rider_build'/name,rom/'Model/Map_obj'/name)
    if 'clampy' in plan:
        run(env,'sprites/clamp_assets.py')
        generated.extend(ROOT/'sprites'/f for f in ('WiiClamp.hpp','WiiClampGame.hpp'))
        generated.append(cache/'rider_build/WiiClampData.hpp')
        for stem in ('Lower','Upper','Eye','Tongue'):
            name='WiiClamp'+stem+'.bcres'
            sync(cache/'rider_build'/name,rom/'Model/Item'/name)
    if 'cloud-blocks' in plan:
        run(env,'sprites/cloud_assets.py')
        generated.extend(ROOT/'sprites'/f for f in ('WiiCloud.hpp','WiiCloudGame.hpp'))
        generated.append(cache/'rider_build/WiiCloudData.hpp')
        for name in ('WiiCloudBlock.bcres','WiiCloudEyes.bcres'):
            sync(cache/'rider_build'/name,rom/'Model/Item'/name)
    if 'rail-cargo' in plan:generated.extend(ROOT/'sprites'/f for f in ('WiiCargo.hpp','WiiCargoGame.hpp'))
    if 'cubes' in plan:generated.extend(ROOT/'sprites'/f for f in ('WiiCube.hpp','WiiCubeGame.hpp'))
    if 'music' in plan:
        songs=sorted((cache/'music/romfs/Sound/Twin').glob('*.bcstm'))
        require(len(songs)==78,'Expected 78 music streams')
        for f in songs:sync(f,rom/'Sound/Twin'/f.name)
    for n,folder in plan.addons.items():
        for filename in catalog.features[n]['files']:sync(folder/'romfs'/filename,rom/filename)
    if 'world-one' in plan:
        # Generators validate their inputs against the shared private cache.
        # Select playable courses only after the last stage writer has run.
        if 'friends' in plan:check_stops(work/'guests/GuestStops.inc')
        keep_world_one(rom/'Course','friends' in plan)
        if 'coin-hunt' in plan:run(env,'course/coin_hunt.py',rom/'Course/W01-20.sarc')
        trim_assets(rom)
    ledger=compile_code(plan,catalog,inputs,work,out,generated,a.debug) if 'engine' in plan else {}
    finalize(plan,out,ledger,a.debug,a.slot)

def build(a,plan,catalog):
    if a.slot:
        require('courses' in plan and 'map' not in plan and re.fullmatch(r'0[1-9]-[0-9]{2}',a.slot),
                '--slot WW-SS requires courses without the campaign map.')
    out=absolute(a.out)
    require(not out.exists(),'Choose a new output directory')
    inputs=paths(a,plan)
    out.parent.mkdir(parents=True,exist_ok=True)
    print('Building',' + '.join(plan.selected),flush=True)
    with ExitStack() as stack:
        if a.work:
            work=absolute(a.work)
            require(work!=out,'Use separate directories for --work and --out')
            work.mkdir(exist_ok=False,parents=True)
        else:work=Path(stack.enter_context(tempfile.TemporaryDirectory(prefix='twin-work-')))
        stage=Path(stack.enter_context(tempfile.TemporaryDirectory(prefix='.twin-',dir=out.parent)))/'overlay'
        stage.mkdir()
        emit(a,plan,catalog,inputs,work,stage)
        require(not out.exists(),'Output now exists. Pick a new path.')
        stage.rename(out)
    print('Verified',len(plan.hooks),'hooks. Private output at',out)
