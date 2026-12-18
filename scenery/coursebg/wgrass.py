"""Build the entrance and goal landscapes of 1-2 from bgA_0102 and bgB_0102.

Each scene keeps Nohara's native scrolling nodes, geometry buffers, material
tracks and stereo pages. The two courses share a donor but have different
camera heights. Generate both with build() after loading the usual paths.
"""
from struct import pack_into, unpack_from

from backdrops import Band, ModelSource, generate, pages

# The three surfaces sample one image. Leave gutters for bilinear filtering.
FAR = (0, 0, 512, 74)
BANK = (0, 76, 512, 151)
NEAR = (0, 154, 512, 256)
STREAMS = ((6, 20), (8, 32), (26, 32), (75, 32),
           (38, 24), (36, 20), (16, 24), (4, 20))


def streams(data):
    """Validate the donor before touching any interleaved vertex data."""
    def rel(p):
        return p + unpack_from('<i', data, p)[0]

    def word(p):
        return unpack_from('<I', data, p)[0]

    end = min(page.offset for page in pages(data).values())
    objects = [pos for pos in range(0, end-64, 4)
               if data[pos+4:pos+8] == b'SOBJ' and word(pos) == 0x10000001]
    if len(objects) != len(STREAMS):
        raise ValueError('Unexpected count of field layers')
    spans = []
    for pos, (count, stride) in zip(objects, STREAMS):
        buffer = rel(rel(pos+60))
        size, first = word(buffer+20), rel(buffer+24)
        if word(buffer+36) != stride or size != count*stride or not 0 < first <= end-size:
            raise ValueError('Unexpected field vertex stream')
        spans.append(range(first, first+size, stride))
    return spans


def _mountain(index, x, y, z, entry):
    # The left and center strips have a coincident pair at x = -17.36.
    # Use their actual vertex groups to keep the two curved caps independent.
    if index in (16, 17, 18, 19, 39, 40, 41, 42, 43, 44):
        center, top, width, column = (-338, 236, 115, 3) if entry else (-252, 205, 137, 3)
        t = (x+111.02)/93.66
    elif x < 80:
        center, top, width, column = (-216, 235, 116, 0) if entry else (-111, 243, 141, 0)
        t = (x+17.37)/92.81
    elif 650 < x < 800:
        center, top, width, column = (92, 188, 120, 3) if entry else (200, 216, 139, 3)
        t = (x-662.4)/111.62
    else:
        return None
    return (center+(t-.5)*width, top if y > 0 else -43, .57*z,
            (column*64+2+60*t)/256, 1-(1 if y > 0 else 126)/128)


def _hill(x, y, entry):
    if x < 80:
        t = (x-10)/60
        center, top, width, col = (94, 182, 47, 1) if entry else (25, 158, 74, 2)
    elif x < 340:
        t = (x-270.32)/59.36
        center, top, width, col = (115, 168, 43, 2) if entry else (270, 103, 51, 1)
    else:
        t = (x-360)/60
        center, top, width, col = (375, 155, 54, 1) if entry else (289, 92, 49, 2)
    return (center+(t-.5)*width, top if y > 0 else top-2*width,
            (col*64+2+60*t)/256, 1-(1 if y > 0 else 126)/128)


def frame(data, entry):
    for group, offsets in enumerate(streams(data)):
        for j, at in enumerate(offsets):
            x, y, z = unpack_from('<3f', data, at)
            uv = at + (24 if offsets.step == 32 else 12)
            u, v = unpack_from('<2f', data, uv)
            if group == 0:
                # Stock geometry maps the whole drop below y = 0 to rows
                # 254.9 and 255. It would stretch one texel into a stripe.
                # Move that join below the iris and show the modeled wall.
                top = 181 if entry else 66
                if j in (1, 3):
                    y, v = top, 1-154/256
                elif j in (0, 2):
                    y, v = top-(168 if entry else 141), 1-252/256
                else:
                    v = 1-255.5/256
                u = .82*u - (.010 if entry else .021)
            elif group == 1:
                y = y*(111/71.5) + (69 if entry else -10)
                v = 1-(76 + (256*(1-v)-120.3)*.855)/256
                u = .53*u + (.016 if entry else -.024)
            elif group == 3:
                position = _mountain(j, x, y, z, entry)
                if position is None:
                    continue
                x, y, z, u, v = position
            elif group == 4 and x < 430:
                x, y, u, v = _hill(x, y, entry)
                # The distant cards already contain their fog tint.
                pack_into('<4B', data, at+20, 255, 255, 255, 255)
            elif group == 6:
                if 140 < y < 220:
                    y += 32
                    u -= .30
                elif 95 < y < 140:
                    y += 5
                    u -= .10
            elif group == 7:
                y = y*(2.04 if entry else 2.76) + (53 if entry else -19)
                v = 1-(2 + (256*(1-v)-19)*.705)/256
            else:
                continue
            if group in (0, 1, 6, 7):
                # Extend the edges past the wider view at the folding beam.
                if x < 0:
                    x -= 135
                elif x > 2700:
                    x += 135
            pack_into('<3f', data, at, x, y, z)
            pack_into('<2f', data, uv, u, v)


def mountains(near, far):
    hills = Band(256, 128)
    # Use the original billboard textures behind the two curved foreground hills.
    for col, color in ((1, 'Y'), (2, 'R')):
        tex = far.images['B_nohara_yama_' + color + '_boke']
        hills.quad(tex, (64*col+3, 3, 58, 122), 106)
    for col, poly, size in ((0, 13, 55), (3, 12, 56)):
        _, tex, s, t, verts, faces = near.draw[poly]
        xx, yy, _ = zip(*(v[0] for v in verts))
        cx, top = .5*(max(xx)+min(xx)), max(yy)
        scale = size/(max(xx)-min(xx))
        left = 64*col
        clip = (left, 0, left+64, 128)

        def project(x, y, z):
            return left+32+(x-cx)*scale, 4+(top-y)*scale, z

        hills.project(near, [poly], 111+col, project, clip)
        # A separate specular pass follows the original vertex normals.
        shine = [(project(*v[0]), v[1], v[3], (*v[2][:3], 42)) for v in verts]
        hills.add(tex, s, t, 11+col, shine, faces, clip)
    return hills


def fields(near, far, entry):
    floor = Band(512, 256)

    def distant(x, y, z):
        return (x+360)*512/720, 41-y*.31, z

    def sky(x, y, z):
        return (x+360)*512/720, (30 if entry else 35)-y*(.27 if entry else .28), z

    def distant_hill(x, y, z):
        return (x+406)*512/720, 41-y*.31, z

    floor.project(far, [10], 105, sky, FAR)
    floor.project(far, [11], 109, sky, FAR)
    floor.project(far, [9], 106, distant_hill, FAR)
    _, tex, s, t, verts, faces = far.draw[6]
    fog = [(distant(*v[0]), v[1], v[3], (*v[2][:3], 0 if v[0][1] > -1 else 225))
           for v in verts]
    floor.add(tex, s, t, 115, fog, faces, FAR)
    floor.project(far, [5, 4, 3], 107, distant, FAR)

    def middle(x, y, z):
        return (x+360)*512/720, 56-y*.88, z

    def plain(x, y, z):
        return (x+360)*512/720, 126-y*.75, z

    def flowers(x, y, z):
        return (x*.76+253 if entry else x*.93+256), (197 if entry else 193)-(y+90)*.60, z+38

    # The middle bank has its own raised grass lip, soil and three shrubs.
    for poly, style in ((9, 118), (8, 116), (10, 117), (11, 119)):
        floor.project(near, [poly], style, middle, BANK)
    floor.project(near, [0, 1, 2, 3, 4], 119, flowers, NEAR)

    # Keep the wall's vertex-painted occlusion and folded rock normals.
    # Lift the blue channel slightly to compensate for the warm material.
    def shaded(color):
        r, g, b, a = color
        return r, g, min(255, round(b*1.13)), a

    _, soil, s, t, verts, faces = near.draw[7]
    points = [(plain(*v[0]), v[1], v[3], shaded(v[2])) for v in verts]
    floor.add(soil, s, t, 81, points, faces, NEAR)
    floor.project(near, [5], 116, plain, NEAR)
    floor.project(near, [6], 117, plain, NEAR)
    return floor


def render(alias, entry):
    atlas = []
    near = ModelSource('bgA_0102', atlas)
    far = ModelSource('bgB_0102', atlas)
    small = Band(128, 32)
    large = Band(128, 64)
    cloud = far.images['B_nohara_kumo2']
    small.quad(cloud, (31, 7, 66, 18), 110)
    large.quad(cloud, (6, 28, 82, 29), 110)
    large.quad(cloud, (83, 1, 41, 17), 110)
    path = generate('Nohara', alias, atlas, {
        'mountain1': (mountains(near, far), .60),
        'ground1': (fields(near, far, entry), .56),
        'cloud1': (small, .7),
        'cloud2': (large, .72),
    })
    data = bytearray(path.read_bytes())
    frame(data, entry)
    path.write_bytes(data)
    return path


def build():
    return render('WEntry', True), render('WPlain', False)


if __name__ == '__main__':
    build()
