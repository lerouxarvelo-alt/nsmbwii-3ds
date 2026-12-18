"""Check atlas occupancy, overlay anchors and the bridge reveal timeline."""
import json
import props
from verify import read_png


def atlas(data, scale):
    suffix = '@2x' if scale == 2 else ''
    width = 256 * scale
    height = 96 * scale
    pixels = read_png(props.DEST / f'Props{suffix}.png', width, height, 4)
    occupied = set()
    for key, count in [('raise',4),('ship',4),('castle',4),('tower',4),('point',2)]:
        clip = data['clips'][key]
        assert len(clip['frames']) == count
        assert 0 <= clip['pivot'][0] < clip['w']
        assert 0 <= clip['pivot'][1] < clip['h']
        unique = set()
        for frame in range(count):
            x = (clip['x']+clip['step']*frame)*scale
            y = (clip['y']-416)*scale
            w,h = clip['w']*scale,clip['h']*scale
            assert 0 < x < x+w < width and 0 < y < y+h < height
            assert y >= 32*scale or x >= 128*scale
            indices = [r*width+c for r in range(y,y+h) for c in range(x,x+w)]
            assert not occupied.intersection(indices)
            occupied.update(indices)
            image = b''.join(pixels[4*i:4*i+4] for i in indices)
            assert sum(a > 40 for a in image[3::4]) > 30*scale**2
            unique.add(image)
            if key == 'point':
                r,_,b,a = image[(w*(h//2)+w//2)*4:][:4]
                assert a > 220 and ((r>b+80) if frame==0 else (b>r+80))
        assert len(unique) == count, key
    assert all(i in occupied for i,a in enumerate(pixels[3::4]) if a)


def geometry(data):
    pos = data['positions']
    assert set(pos) == set('12345678')
    assert pos['8']['ship'] == [237,425,77,57]
    assert pos['3']['castle'] == [804,91,40,21]
    for world, table in pos.items():
        cam = props.CAMERAS[int(world)]
        assert 'tower' in table
        assert ('castle' in table) == (world != '8')
        assert ('ship' in table) == (world in '468')
        for x,y,w,h in table.values():
            assert 0 <= x < x+w <= cam.width and 0 <= y < y+h <= cam.height
    bridge = data['bridge']
    rect = bridge['rect']
    assert rect == [168,232,104,240]
    path = props.CACHE / 'variants' / 'patches.json'
    if path.exists():
        window = json.loads(path.read_text())['W8bridgeOnly']
        assert [window[k] for k in ('x','y','width','height')] == rect
    steps = bridge['landings']
    assert len(steps) == 16
    assert [s['tick'] for s in steps] == [65,95,125,145,155,160,190,200,215,245,275,285,305,325,340,350]
    assert steps[-1]['tick'] < bridge['duration'] and steps[-1]['height'] == 0
    assert all(a['height'] > b['height'] for a,b in zip(steps,steps[1:]))
    for item in steps:
        x,y,w,h = rect
        assert x <= item['x'] < x+w and y+item['height'] <= item['y'] < y+h

def terrain():
    from render import landmarks
    from maps import SOURCE
    for world,name,num in ((2,'cobSandpillar',3),(6,'cobDokanRoute',5),(8,'cobfirepillar',3)):
        anchors = []
        for area, model in props.parts(world):
            points = props.nodes(model)
            camera = props.camera(world,area)
            anchors.extend(item for item in landmarks(world,camera,points) if item[0]==name)
        assert len(anchors)==num and (SOURCE/(name+'.arc')).is_file()
        if world==6:
            assert sorted(round(item[3]) for item in anchors) == [85,150,200,220,370]
        if world==2:
            assert sorted(round(item[2][5]*210) for item in anchors) == [153,173,210]


if __name__ == '__main__':
    if not __debug__:
        raise RuntimeError('Assertions must be enabled')
    data = json.loads((props.DEST/'Props.json').read_text())
    assert data['patch'] == [0,416,256,96]
    assert [data['atlasWidth'],data['atlasHeight']] == [256,512]
    atlas(data,1)
    atlas(data,2)
    geometry(data)
    terrain()
    print('18 event cells checked at both sizes, 18 map placements, 11 terrain props, 16 bridge landings.')
