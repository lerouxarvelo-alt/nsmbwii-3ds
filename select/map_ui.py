"""Build one native map layout per region. Only the current map is resident."""
from ui import *
def add(images,key,tex='TwinGlyph',n=1,src=(0,0,20,24)):
    for i in range(n):
        images.append([key+(str(i) if n>1 else ''),tex,0,0,*src])
def make(rom,regen=True):
    tool=OUT/'encode'
    src=S/'encode.cpp'
    if not tool.exists() or tool.stat().st_mtime<max(src.stat().st_mtime,(BASE/'tiles/bake.cpp').stat().st_mtime):
        subprocess.run(shlex.split(os.environ.get('CXX','c++'))+['-std=c++17','-O3',str(src),'-o',str(tool)],check=True)
    if not (OUT/'GameFaces.json').exists():
        from game_faces import prepare
        prepare(GOLD,OUT,Darc,rom)
    grass=os.environ.get('TWIN_GRASSLAND')=='1'
    if grass:
        sys.path.insert(0,str(BASE/'modules/grassland'))
        from board_art import prepare as prepare_board
        prepare_board(GOLD,OUT,Darc)
    draw('board')
    gold_hud=os.environ.get('TWIN_MAP_HUD')=='1'
    if gold_hud:
        sys.path.insert(0,str(BASE/'modules/map-hud'))
        from gold_marks import create
        create(GOLD,OUT,Darc,grass=grass)
    stock=os.environ.get('TWIN_STOCK')!='0'
    if stock:draw('stock')
    if regen:draw('scene_texture')
    draw('walk')
    if os.environ.get('TWIN_CINEMA')=='1':
        top=[['WiyMovie','WSceneryFilm',0,0,0,0,400,240,400,240,True]]
        bottom=[['WiySkip','WScenerySkip',0,0,0,0,320,240,320,240,True],
                ['WiyBar','WScenerySkip',34,174,33,245,254,6,1,6,True]]
        append(GOLD/'MapSceneTop.arc',rom/'WiiMovie.arc',top,'MapSceneTop_00.bclyt')
        append(GOLD/'CourseSelect.arc',rom/'WiiStory.arc',bottom,'CourseSelect_00.bclyt')
    if os.environ.get('TWIN_CREDITS')=='1':
        score=[['WiyScore','WSceneryScores',0,0,0,0,320,240,320,240,True]]
        add(score,'WiyTally','WSceneryScores',20)
        add(score,'WiyBadge','WSceneryScores',4)
        add(score,'WiyRecord','WSceneryScores')
        append(GOLD/'PlaySceneInfoMeter.arc',rom/'WiiScores.arc',score,'PlaySceneInfoMeter_00.bclyt')
    arc=Darc(GOLD/'PlaySceneMarioIcon.arc')
    (OUT/'TwinFace.bclim').write_bytes(arc.get('tt_IconMario_00.bclim'))
    if os.environ.get('TWIN_HERO_MOTION')=='1':
        sys.path.insert(0,str(BASE/'scenery/player'))
        from hero_face import luigi_face
        side=Darc(GOLD/'PlaySceneLuijiIcon.arc').get('tt_LuijiSide_00.bclim')
        (OUT/'TwinLuFe.bclim').write_bytes(luigi_face(side,arc.get('tt_IconMario_00.bclim')))
    for i in range(1,10):
        geom=json.loads((CACHE/'scenery/out'/('W%d.json'%i)).read_text())
        W,H=geom['width'],geom['height']
        a=[['WiyScene','WScenery%d'%i,0,0,0,0,W,H,W,H,True]]
        island=i==1 and os.environ.get('TWIN_GRASSLAND')=='1'
        if island:
            a[0][6:8]=[W//2,H//2]
            add(a,'WiySky','WScenerySky',src=(0,0,1024,128))
            add(a,'WiyVapor','TwinEventBreeze',9,src=(0,0,64,32))
            add(a,'WiyAft','WSceneryHill0',src=(0,0,8,8))
        if os.environ.get('TWIN_LANDSCAPES')=='1':
            for p in range(2):
                suffix=str(p)
                tex='WSceneryLocal'+suffix
                if i==1:
                    stub=bytearray((OUT/'WScenery1.bclim').read_bytes()[-40:])
                    pack_into('<I',stub,12,72)
                    pack_into('<HHII',stub,28,8,8,10,32)
                    (OUT/(tex+'.bclim')).write_bytes(bytes(32)+stub)
                if island:
                    tex='WSceneryHill'+suffix
                    pack_into('<I',stub,12,104)
                    pack_into('<HHII',stub,28,8,8,11,64)
                    (OUT/(tex+'.bclim')).write_bytes(bytes(64)+stub)
                add(a,'WiyLocal'+suffix,tex,src=(0,0,8,8))
        if island:
            rhythm=json.loads((CACHE/'scenery/routes/routes.json').read_text())['worlds']['1']['rhythm']
            add(a,'WiyPlant','WSceneryHill0',rhythm['visible'],src=(0,0,8,8))
            if os.environ.get('TWIN_HOUSE_EVENTS')=='1':
                add(a,'WiyPlot','WSceneryHill0',3,src=(0,0,8,8))
        if os.environ.get('TWIN_SCENERY_MOTION')=='1':
            if i==1:
                stub=bytearray((OUT/'WScenery1.bclim').read_bytes()[-40:])
                pack_into('<I',stub,12,168)
                pack_into('<HHII',stub,28,8,8,8,128)
                (OUT/'LightMask.bclim').write_bytes(bytes(128)+stub)
            add(a,'WiyLight','LightMask',src=(0,0,8,8))
        plains = i==1 and os.environ.get('TWIN_ROUTE_EVENTS')=='1'
        if plains:
            manifest=json.loads((CACHE/'scenery/routes/routes.json').read_text())
            add(a,'WiyRoad','TwinEventPaths',len(manifest['worlds']['1']['roads']['paths']))
        if os.environ.get('TWIN_ROUTE_EVENTS')=='1' and i in (1,2,3,6,7,8):
            add(a,'WiyRoute','TwinEventRoute%d'%i,9 if i==8 else 4)
        if os.environ.get('TWIN_MAP_GROWTH')=='1':
            if i==6:add(a,'WiyPipe','TwinEventPipes',5)
            if i==7:add(a,'WiyStem','TwinEventStems',3 if os.environ.get('TWIN_SKY_GATE')=='1' else 2)
        if os.environ.get('TWIN_VINE_EVENTS')=='1' and i==5:
            add(a,'WiyVine','TwinEventVine',22)
        events='TwinEvent%d'%i
        if i in (3,8):add(a,'WiyPatch','TwinPatch%d'%i)
        if os.environ.get('TWIN_SWITCH_EVENTS')=='1' and i==3:
            add(a,'WiySwitch','TwinPatch3')
        if not island:add(a,'WiyAir',events,4)
        if os.environ.get('TWIN_UNLOCKS')!='0':add(a,'WiyGlow',n=16)
        motion=os.environ.get('TWIN_MAP_PROPS')=='1'
        action=os.environ.get('TWIN_MAP_ACTION')=='1'
        if motion:
            add(a,'WiyAirship','TwinWalk')
            if action and os.environ.get('TWIN_LANDSCAPES')=='1':
                for j in ('0','1'):
                    add(a,'WiyDoor'+j,('WSceneryHill' if island else 'WSceneryLocal')+j,src=(0,0,8,8))
            else:
                add(a,'WiyDoor','WScenery%d'%i if action else 'TwinWalk',2)
            if island:add(a,'WiyPortal','WSceneryHill0',2,src=(0,0,8,8))
            add(a,'WiyRaise','TwinWalk',2)
        from routes import graph
        friends=os.environ.get('TWIN_FRIENDS')=='1'
        if friends:
            add(a,'WiyStump','TwinEventFriend')
            add(a,'WiyGift','TwinEventFriend')
            if island and os.environ.get('TWIN_HOUSE_EVENTS')=='1':
                add(a,'WiyPopBase','TwinEventFriend')
                add(a,'WiyPopTop','TwinEventFriend')
                add(a,'WiyPoof','TwinEventFriend',11)
        if plains:
            add(a,'WiySpot','TwinEventPaths',len(graph(i)[0]))
            if os.environ.get('TWIN_HINT_THEATER')!='1':add(a,'WiyPeach','TwinEventPaths')
        else:
            add(a,'WiySpot',n=len(graph(i)[0]))
        add(a,'WiyBanner','TwinWalk' if action else events,2)
        add(a,'WiyFlag',n=4)
        add(a,'WiyPrize',events,4)
        if island:add(a,'WiyLookout','TwinEventGuard',src=(0,0,32,32))
        add(a,'WiyShadow');add(a,'WiyMario','TwinWalk',src=(1,1,30,30))
        if os.environ.get('TWIN_AVATARS')=='1':
            if i==1:
                stub=bytearray((OUT/'WScenery1.bclim').read_bytes()[-40:])
                pack_into('<I',stub,12,168)
                pack_into('<HHII',stub,28,8,8,8,128)
                (OUT/'BigWalker.bclim').write_bytes(bytes(128)+stub)
            add(a,'WiyPlayer','BigWalker',src=(0,0,8,8))
        if i==8 and os.environ.get('TWIN_TRANSIT')=='1' and os.environ.get('TWIN_ROUTE_EVENTS')=='1':
            add(a,'WiyPier','TwinEventRoute8')
        if friends and i==1:
            add(a,'WiyRunShade','TwinMark')
            add(a,'WiyKidShade','TwinMark')
            add(a,'WiyKidnap','TwinEvent1')
            add(a,'WiyRunaway','TwinEventGuest')
            add(a,'WiyAlarm','TwinMark')
        if island:
            add(a,'WiyWake','TwinMark')
            add(a,'WiyBow','WSceneryHill0',src=(0,0,8,8))
        if i==1 and os.environ.get('TWIN_MAP_ARRIVAL')=='1':
            add(a,'WiyLarry','TwinKoopa')
            add(a,'WiyArrival','TwinEventArrival')
        add(a,'WiyPoint')
        if friends:add(a,'WiyHelp','TwinEventFriend')
        add(a,'WiyLevelBg');add(a,'WiyLevel',n=7)
        add(a,'WiyLivesBg');add(a,'WiyFace','TwinFace',src=(0,0,32,32))
        add(a,'WiyLives',n=4)
        add(a,'WiyEnter');add(a,'WiyButton')
        add(a,'WiyBubble')
        if gold_hud:
            a=[row for row in a if row[0] not in ('WiyEnter','WiyLivesBg','WiyLevelBg','WiyPoint') and not row[0].startswith('WiyFlag')]
            add(a,'WiyTotal','GoldMarks',5)
            if i==1 and os.environ.get('TWIN_HINT_THEATER')=='1':
                add(a,'WiyPeachIcon','TwinEventCastle',src=(0,0,32,32))
        for z in a:
            if island and os.environ.get('TWIN_HOUSE_EVENTS')=='1' and z[1]=='TwinEventFriend':
                z[1]='TwinEventHouses'
            if z[0].startswith(('WiyGlow','WiyShadow','WiyFlag','WiyEnter','WiyBubble')):z[1]='TwinMark'
            if gold_hud and z[1] in ('TwinGlyph','GoldMarks'):
                z[1]='LeafMarks' if island else 'GoldMarks'
        append(GOLD/'MapSceneTop.arc',rom/('WiiWorld%02d.arc'%i),a,'MapSceneTop_00.bclyt')
        for z in a:
            if z[1]=='TwinWalk':z[1]='TwinLuigi'
            if z[1]=='TwinFace' and os.environ.get('TWIN_HERO_MOTION')=='1':z[1]='TwinLuFe'
        append(GOLD/'MapSceneTop.arc',rom/('WiiLuigi%02d.arc'%i),a,'MapSceneTop_00.bclyt')
    b=[['WiyBoard','TwinBoard',0,0,0,0,320,240,320,240,True]]
    add(b,'WiyWorld','TwinBoard',9)
    add(b,'WiyLock','TwinNumbers',9)
    add(b,'WiyCurrent','TwinBoard')
    add(b,'WiyName',n=7)
    for i in range(15):
        add(b,'WiySlot'+str(i),'TwinBoard')
        add(b,'WiyLabel'+str(i))
        add(b,'WiyCoins'+str(i))
    if friends:
        add(b,'WiyGiftTag','TwinBoard')
        add(b,'WiyHelpTag','TwinNumbers')
    if os.environ.get('TWIN_UNLOCKS')!='0':add(b,'WiyNew','TwinBoard')
    add(b,'WiyWarn','TwinBoard')
    if os.environ.get('TWIN_MILESTONES')=='1':
        add(b,'WiyHint','TwinBoard')
        add(b,'WiyRequired','TwinNumbers')
    if stock:
        b.append(['WiyBagDim','TwinKit',0,0,208,196,16,16,320,240])
        b.append(['WiyBag','TwinKit',32,43,0,0,256,131])
        add(b,'WiyBagFocus','TwinKit')
        add(b,'WiyCount',n=14)
        add(b,'WiyBonus','TwinKit')
    for z in b:
        if grass and (z[0].startswith('WiyLock') or z[0] in ('WiyName5','WiyName6')):
            z[1]='TwinBoard'
        if z[1]=='TwinGlyph':z[1]='TwinNumbers'
    append(GOLD/'CourseSelect.arc',rom/'WiiBoard.arc',b,'CourseSelect_00.bclyt')
    # Combined residency above 900 KiB can exhaust the layout heap when
    # entering a region from File Select, even if reloads from the map work.
    max_pair=max(q.stat().st_size for q in rom.glob('Wii*0?.arc'))+(rom/'WiiBoard.arc').stat().st_size
    if (rom/'WiiMovie.arc').is_file():
        max_pair=max(max_pair,(rom/'WiiMovie.arc').stat().st_size+(rom/'WiiStory.arc').stat().st_size)
    print('Largest map and board pair',max_pair,'bytes')
    if max_pair>880*1024:raise ValueError(f'Wii map layout pair exceeds 880 KiB by {max_pair-880*1024} bytes')
if __name__=='__main__':
    make(BASE/sys.argv[1]/'azahar/load/mods/0004000000137E00/romfs/Layout','quick' not in sys.argv)
