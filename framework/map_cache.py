"""Keep the selected overworld, generated map tables and texture pages together."""
import json
from struct import unpack_from
from zlib import crc32


def check_map(cache, plan):
    if 'landscapes' not in plan and 'route-events' not in plan:
        return
    art=cache/'scenery'
    routes=art/'routes'
    on='grassland' in plan
    rebuild=' Rebuild the selected preset without --prepared.'

    def need(valid,detail):
        if not valid:
            raise ValueError('World 1 map: '+detail+'.'+rebuild)

    def read(path,size=None):
        need(path.is_file(),'missing '+path.name)
        if size is not None:
            need(path.stat().st_size==size,'wrong size for '+path.name)
        return path.read_bytes()

    if 'landscapes' in plan:
        data=read(art/'landscape/W1.bin',32+1024*(1024 if on else 512))
        want=(0x474c5754,3 if on else 1,1,2048,512,1024,512,2)
        need(unpack_from('<8I',data)==want,'W1.bin does not match the grassland selection')
    if 'route-events' not in plan:
        return
    table=read(routes/'RouteData.inc')
    for key in (b'namespace rhythm {',b'namespace gates {'):
        need((key in table)==on,'RouteData.inc does not match the grassland selection')
    if not on:
        return
    manifest=json.loads(read(routes/'routes.json'))
    world=manifest['worlds']['1']
    need(all(k in world for k in ('roads','rhythm','gates')),'incomplete stage data')
    need(manifest.get('mapProps')==('map-motion' in plan),'the scenery and map-motion settings differ')
    if 'house-events' in plan:
        need(len(world['gates'].get('plots',[]))==3 and b'Panel clearings[]' in table,
             'missing backdrops for the cleared houses')
        need(read(art/'friends/World1Houses.png')[:8]==b'\x89PNG\r\n\x1a\n',
             'missing World 1 house sheet')
        need(b'houseDustFrames[][11]' in read(art/'friends/FriendsData.inc'),
             'missing house departure effect')
    page=read(routes/'G1.bin',16+65536)
    need(unpack_from('<4I',page)==(0x31455447,1,65536,crc32(page[16:])),'door page failed its header or checksum check')
    ship=read(routes/'B1.bin',16+512*512)
    need(unpack_from('<4I',ship)==(0x31534641,1,512*512,crc32(ship[16:])),'ship page failed its header or checksum check')
    for stem,w,h in (('Base1Sky',1024,128),('Base1Cloud',64,32),('Lookout',256,128)):
        data=read(routes/(stem+'.png'))
        need(len(data)>=24 and data[:8]==b'\x89PNG\r\n\x1a\n' and unpack_from('>II',data,16)==(w,h),
             'missing or out of date '+stem)
    return world
