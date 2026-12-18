"""Expose the Wii upper-castle branch as a distinct map-only stop."""
PATH = ('W706', 'F101', 'F102', 'K251', 'K252', 'K253', 'K254', 'F103', 'F7C0')


def append(land, nodes, edges):
    if land.w != 7 or any(s == 25 for s, *_ in nodes):
        raise ValueError('The upper castle branch belongs to World 7 only')
    path = [[*land.points[PATH[0]], 0]]
    for a, b in zip(PATH, PATH[1:]):
        kind = land.edges[a][b]
        if kind not in ('道', 'ジャンプ', 'ツタ'):
            raise ValueError(f'Unexpected movement on upper castle path {a} to {b}')
        path.append([*land.points[b], int(kind == 'ジャンプ')])
    if sum(p[2] for p in path) != 3:
        raise ValueError('Upper castle path should contain three brick jumps')
    nodes.append((25, *land.points[PATH[-1]]))
    edges.append((6, 25, 2, path))
