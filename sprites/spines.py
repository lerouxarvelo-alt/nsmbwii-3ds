"""Fit Wii 8-7's tracks to Gold's head, rib and tail bone actors.

Each track starts at the original rear coupler. Gold moves all three
sections as a single carrier, so sharp corners need clearance for both
ends. Tile coordinates describe the back of the 16-tile train.
"""

TRACKS = {
    (1, 64): (
        (49, 33), (60, 33), (71, 24), (74, 24), (89, 39), (92, 39),
        (97, 35), (102, 35), (106, 39), (110, 39), (114, 35), (119, 35),
        (124, 39), (128, 39), (145, 21), (151, 21), (164, 33), (173, 33),
        (176, 36), (184, 36), (188, 39), (197, 39), (200, 40), (207, 39),
        (211, 37), (215, 37), (219, 39), (222, 39), (226, 37), (228, 37),
        (232, 39), (235, 39), (239, 37), (241, 37), (245, 39), (248, 39),
        (251, 37),
    ),
    (1, 306): (
        (291, 27), (301, 27), (305, 24), (309, 24), (328, 39),
        (337, 38), (341, 39), (347, 38), (354, 39), (359, 38),
        (367, 38), (370, 34), (374, 34), (377, 38), (388, 38),
        (391, 34), (395, 34), (398, 38), (409, 38), (412, 34),
        (415, 34), (418, 30), (421, 30), (424, 34), (436, 34),
        (445, 39), (454, 34), (460, 34), (468, 39), (478, 35),
        (487, 34), (497, 39), (507, 35), (516, 34), (520, 38),
    ),
    (2, 67): (
        (52, 43), (69, 43), (86, 58), (96, 58), (107, 55),
        (114, 56), (119, 57), (124, 56), (131, 53), (141, 56),
        (149, 57), (158, 58), (176, 58), (179, 56), (186, 56),
        (190, 58), (195, 54), (197, 54), (201, 56), (206, 52),
        (208, 52), (212, 54), (217, 50), (219, 50), (223, 52),
        (228, 48), (239, 48), (244, 50), (255, 39), (267, 39),
        (286, 58), (295, 58), (306, 51), (320, 58), (328, 58),
        (334, 53), (338, 53), (342, 57),
    ),
    (2, 395): (
        (380, 45), (390, 45), (395, 41), (398, 41), (416, 58),
        (424, 58), (430, 55), (469, 55), (474, 58), (541, 58),
        (546, 56), (555, 56), (560, 58), (574, 58), (594, 54), (603, 56),
    ),
    (2, 421): (
        (406, 35), (428, 35), (440, 52), (477, 52), (487, 57),
        (544, 57), (548, 56), (556, 56), (561, 58), (573, 58),
        (594, 54), (603, 56),
    ),
}


def add(course, x, y, z):
    route = TRACKS.get((course.area, x // 16))
    if not route:
        return False
    nodes = [(i * 16, j * 16 + 16) for i, j in route]
    path = course.newpath(nodes, 3.15)
    if not path or path > 15:
        raise ValueError("8-7 needs a free four-bit path ID")
    movement = course.link(("spine", z, x, y))
    # The event bitset survives a pipe transition. A train in area 2
    # must not set off while Mario is riding a train in area 1.
    event = (47 if course.area == 1 else 50) + movement
    # Bone platforms switch on their movement controller when a player
    # boards any part of the train. Reuse the actor relationships in 6-2.
    left, top = nodes[0]
    course.add(188, (path << 20) | 0x80008, f=event, m=movement, x=left, y=top)
    for offset, kind in ((0, 2), (4, 1), (11, 0)):
        course.add(257, 0x01000000, f=event, m=movement, x=left + 16 * offset,
                   y=top - 16, d2=kind)
    return True
