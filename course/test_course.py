"""Synthetic tests. No commercial game data, external tools or saves are needed."""
import os
import unittest
from struct import pack, unpack_from
from unittest.mock import patch

import backgrounds
import boss
import extras
import gold
import routes
import wii


def synthetic_u8():
    """Build the smallest useful nested input with a single one-byte member."""
    names = b"\0course\0course1.bin\0"
    table = pack(">III", 0x01000000, 0, 3)
    table += pack(">III", 0x01000001, 0, 3)
    table += pack(">III", 8, 128, 1)
    header = pack(">IIII16x", wii.U8_MAGIC, 32, len(table) + len(names), 128)
    return (header + table + names).ljust(128, b"\0") + b"z"


def area(target=None):
    """A synthetic one-zone area containing a start and an optional outbound pipe."""
    parts = [b""] * 17
    parts[1] = bytes(24)
    parts[6] = pack("<HH4x4BxB2xH6x", 16, 16, 0, 0, 0, 0, 0, 128)
    if target is not None:
        parts[6] += pack("<HH4x4BxB2xH6x", 128, 128, 1, target, 0, 3, 0, 0)
    parts[7] = b"\xff" * 4
    parts[9] = pack("<4H20x", 0, 0, 320, 192)
    return parts


class WiiFormat(unittest.TestCase):
    def test_directory(self):
        files = wii.load_wii(synthetic_u8())
        self.assertEqual(files, {"course/course1.bin": b"z"})
        self.assertEqual(wii.areas(files), [1])

    def test_invalid_member(self):
        broken = synthetic_u8().replace(b"course1.bin", b"../../.file")
        with self.assertRaises(ValueError):
            wii.load_wii(broken)
        with self.assertRaises(ValueError):
            wii.load_wii(synthetic_u8()[:-1])
        with self.assertRaises(ValueError):
            wii.load_wii(b"bad")

    def test_section_bounds(self):
        data = pack(">II", 112, 1) + bytes(104) + b"a"
        self.assertEqual(wii.blocks(data), [b"a"] + [b""] * 13)
        with self.assertRaises(ValueError):
            wii.blocks(data[:-1])

    def test_record_terminator_and_alignment(self):
        self.assertEqual(wii.rows(b"aabb\xff", 2, b"\xff"), [b"aa", b"bb"])
        for bad in (b"aabb", b"aab\xff"):
            with self.assertRaises(ValueError):
                wii.rows(bad, 2, b"\xff")


class GoldFormat(unittest.TestCase):
    def test_deterministic_packing(self):
        files = {"course/course1.bin": b"first", "course/course1_bgdatL0.bin": b"ab"}
        packed = gold.sarc(files)
        self.assertEqual(gold.load_gold(packed), files)
        self.assertEqual(gold.sarc(dict(reversed(list(files.items())))), packed)

    def test_sarc_integrity(self):
        packed = bytearray(gold.sarc({"test": b"x"}))
        with self.assertRaises(ValueError):
            gold.load_gold(packed[:-1])
        packed[32] ^= 1
        with self.assertRaises(ValueError):
            gold.load_gold(packed)

    def test_section_offsets_and_padding(self):
        pieces = [bytes([n]) * n for n in range(17)]
        data = gold.rebuild(pieces)
        self.assertTrue(all(unpack_from("<I", data, n * 8)[0] % 4 == 0 for n in range(17)))
        self.assertEqual(gold.blocks(data), pieces)
        with self.assertRaises(ValueError):
            gold.blocks(data[:-1])
        with self.assertRaises(ValueError):
            gold.rebuild(pieces[:-1])

    def test_tileset_names(self):
        names = ["J_Test", "M_Test", "", ""]
        self.assertEqual(gold.names(gold.encode_names(names)), names)
        with self.assertRaises(ValueError):
            gold.encode_names(["x" * 32, "", "", ""])


class RoomGraph(unittest.TestCase):
    def test_moving_block_shape_limit_counts_variants_once(self):
        room = area()
        shapes = [extras.actor(250, 40, 96)[:12] + bytes([n, 0]) + bytes(10)
                  for n in range(16)]
        shapes += [extras.actor(192, 48, 80)[:12] + bytes([0xD8, n]) + bytes(10)
                   for n in (0xB1, 0xB2, 0xB3)]
        room[7] = b"".join(shapes) + routes.FF
        self.assertIn(("too-many-block-shapes", 1, 19),
                      routes.review("01-20", {1: room})["errors"])
        room[7] = b"".join(shapes[:-1] * 3) + routes.FF
        self.assertFalse(routes.review("01-20", {1: room})["errors"])

    def test_whole_star_coin_fits_camera_bounds(self):
        for y, outside in ((15, True), (16, False), (176, False), (177, True)):
            room = area()
            room[9] = pack("<4H20x", 0, 16, 320, 192)
            room[7] = extras.actor(219, 48, y) + room[7]
            audit = routes.review("01-01", {1: room})
            error = ("coin-outside-camera", (1, 0), 0, 48, y)
            self.assertEqual(error in audit["errors"], outside)

    def test_links_and_errors(self):
        _, _, _, reachable, errors = routes.graph({1: area(2), 2: area()})
        self.assertFalse(errors)
        self.assertEqual(set(reachable), {(1, 0), (2, 0)})
        _, _, _, _, errors = routes.graph({1: area(2)})
        self.assertEqual(errors[0][0], "broken-exit")

    def test_dangling_collectible(self):
        second = area()
        second[7] = pack("<HHH18x", 219, 48, 48) + second[7]
        audit = routes.review("01-33", {1: area(), 2: second})
        self.assertEqual(audit["errors"][0][0], "unreachable-coin")

    def test_exclusive_arena_must_be_reachable_and_match_its_marker(self):
        room = area()
        room[9] = pack("<4H20x", 64, 320, 320, 192)
        room[10] = boss.exclusive_marker("08-22")
        self.assertEqual(room[10][8], 241)
        linked = routes.review("08-22", {1: area(2), 2: room})
        self.assertIn(((2, 0), "exclusive"), linked["goals"])
        self.assertNotIn(("invalid-custom-arena", (2, 0)), linked["errors"])
        unreachable = routes.review("08-22", {1: area(), 2: room})
        self.assertIn(("unreachable-goal", (2, 0), "exclusive"), unreachable["errors"])
        room[9] = pack("<4H20x", 64, 320, 336, 192)
        altered = routes.review("08-22", {1: area(2), 2: room})
        self.assertIn(("invalid-custom-arena", (2, 0)), altered["errors"])


class BattleSelection(unittest.TestCase):
    def test_roy_requires_both_wall_controllers(self):
        chamber = area()
        chamber[7] = pack("<HHH18x", 211, 992, 480) + chamber[7]
        missing = routes.review("02-22", {1: chamber})
        self.assertTrue(any(e[0] == "roy-walls" for e in missing["errors"]))
        for x, flag in ((704, 1), (1072, 0)):
            chamber[7] = pack("<HHH2xI12x", 212, x, 336, flag) + chamber[7]
        valid = routes.review("02-22", {1: chamber})
        self.assertFalse(any(e[0] == "roy-walls" for e in valid["errors"]))

    def test_independent_tower_and_ship_options(self):
        with patch.dict(os.environ, {"TWIN_TOWERS": "0", "TWIN_EXCLUSIVES": "0"}):
            self.assertTrue(all(boss.encounter(k) == v for k, v in boss.DONORS.items()))
            os.environ["TWIN_TOWERS"] = "1"
            for key, rematch in boss.TOWER_FIGHTS.items():
                self.assertEqual(boss.encounter(key), rematch)
            self.assertEqual(boss.encounter("08-22"), boss.DONORS["08-22"])
            os.environ["TWIN_EXCLUSIVES"] = "1"
            for key, (marker, name) in boss.EXCLUSIVES.items():
                self.assertEqual(boss.exclusive_marker(key)[8], marker)
                self.assertEqual(boss.encounter(key)[2], name)
            self.assertEqual(boss.encounter("08-24"), boss.CASTLES["08-24"])
            os.environ["TWIN_TOWERS"] = "0"
            self.assertEqual(boss.encounter("01-22"), boss.DONORS["01-22"])
            self.assertEqual(boss.encounter("08-22")[2], "Kamek")

    def test_sky_route_preserves_stock_fallback(self):
        def context():
            return {"entrances": [dict(id=4), dict(id=32, type=0, flags=128)]}
        with patch.dict(os.environ, {"TWIN_SKY_GATE": "0"}):
            linked = context()
            extras.crosslinks("07-24", 1, linked)
            landing, portal = linked["entrances"]
            self.assertEqual((landing["type"], portal["destid"]), (7, 4))
            self.assertEqual(linked["extraTiles"], [extras.tile(75, 247, 38, 2, 2)])
            os.environ["TWIN_SKY_GATE"] = "1"
            separate = context()
            extras.crosslinks("07-24", 1, separate)
            landing, portal = separate["entrances"]
            self.assertEqual((landing["type"], landing["y"]), (0, 400))
            self.assertEqual(portal, dict(id=32, type=0, flags=128))
            self.assertNotIn("extraTiles", separate)
            self.assertFalse(extras.sky_gate("07-22"))


class TransferAdaptation(unittest.TestCase):
    def test_grass_sits_on_mushroom_and_keeps_nearby_tiles(self):
        cap = extras.actor(124, 2408, 672, settings=11 << 12)
        grass = extras.tile(0x1029, 150, 40)
        other = (extras.tile(0x102D, 149, 41) + extras.tile(0x1029, 170, 40)
                 + extras.tile(32, 150, 40) + b"\xff\xff")
        layers = {1: grass + other}
        ctx = dict(entrances=[], native_layers=layers, stats={})
        extras.adapt_transfers("01-05", 2, ctx, [cap])
        self.assertEqual(layers[1], grass + other)
        extras.adapt_transfers("01-05", 1, ctx, [cap])
        self.assertEqual(layers[1], extras.tile(0x1029, 150, 41) + other)
        self.assertEqual(ctx["stats"]["transferAdjustments"], [dict(mushroomDecorations=1)])

    def test_castle_start_preserves_course_end_and_themed_model(self):
        z = dict(id=0, x=528, y=256, w=6800, h=385)
        ctx = dict(entrances=[], zones=[z], stats={})
        for _ in range(2):
            extras.adapt_transfers("01-01", 1, ctx, [])
        self.assertEqual(z["x"], 672)
        self.assertEqual(z["x"] + z["w"], 7328)
        with patch.object(backgrounds, "OVERRIDES", {"WGrass"}):
            self.assertEqual(backgrounds.replacement("01-01", "Nohara_Castle", 258, 258),
                             "Nohara_Castle")
            self.assertEqual(backgrounds.replacement("01-02", "Nohara", 258, 258),
                             "WGrass")

    def test_star_coin_camera_preserves_floors_and_adjacent_rooms(self):
        high = dict(id=1, y=1008, h=272)
        low = dict(id=0, y=1008, h=272)
        ctx = dict(entrances=[], zones=[high, low], stats={})
        extras.adapt_transfers("01-02", 1, ctx, [])
        self.assertEqual(ctx["stats"], {})
        extras.adapt_transfers("01-02", 2, ctx, [])
        self.assertEqual(high, dict(id=1, y=944, h=336))
        self.assertEqual(low, dict(id=0, y=1008, h=272))
        self.assertEqual(ctx["stats"]["transferAdjustments"], [dict(zone=1, ceiling=944)])
        high.update(y=928, h=352)
        extras.adapt_transfers("01-02", 2, ctx, [])
        self.assertEqual(high, dict(id=1, y=928, h=352))

    def test_directional_entry_fix(self):
        entry = dict(id=1, type=3, x=100, y=100, destid=8)
        ctx = dict(entrances=[entry], stats={})
        extras.adapt_transfers("02-05", 1, ctx, [])
        self.assertEqual(ctx["stats"], {})
        self.assertEqual(entry["type"], 3)
        extras.adapt_transfers("02-05", 2, ctx, [])
        self.assertEqual(entry, dict(id=1, type=4, x=100, y=100, destid=8))
        self.assertEqual(ctx["stats"]["transferAdjustments"], [dict(entry=1, type=4)])

    def test_airship_pipe_keeps_other_actors(self):
        original = extras.actor(115, 3984, 640)
        keep = [extras.actor(115, 3888, 640), extras.actor(137, 3984, 640)]
        actors = keep + [original]
        ctx = dict(entrances=[], stats={})
        extras.adapt_transfers("08-38", 1, ctx, actors)
        self.assertEqual(actors, keep)
        self.assertEqual(ctx["extraTiles"], [extras.tile(75, 249, 35, 2, 6)])

    @patch.dict(os.environ, {"TWIN_SECRETS": "1"})
    def test_mini_tunnels_keep_full_width_and_native_layers(self):
        parts = ((49, 4, 2), (73, 6, 2), (79, 6, 2), (255, 9, 4))
        pipes = b"".join(
            extras.tile(77, x, 45, n, 2) + extras.tile(78, x + n, 45, w - n, 2)
            for x, w, n in parts
        )
        markers = b"".join(extras.tile(74, x, 45) for x in (49, 52, 73, 84, 255, 263))
        ordinary = extras.tile(74, 100, 45)
        junction = extras.tile(110, 259, 46)
        layers = {0: junction + b"\xff\xff", 1: markers + pipes + extras.tile(8, 79, 45) +
                  ordinary + b"\xff\xff", 2: extras.tile(1, 48, 46, 6) + b"\xff\xff"}
        ctx = dict(entrances=[], stats={}, native_layers=layers)
        rear = bytearray(extras.actor(22, 4144, 720, settings=5))
        rear[17] = 1
        coin = extras.actor(55, 800, 728)
        actors = [coin, bytes(rear)]
        extras.adapt_transfers("01-03", 1, ctx, actors)
        self.assertEqual(layers[0], pipes + junction + b"\xff\xff")
        self.assertEqual(layers[1], pipes + ordinary + b"\xff\xff")
        self.assertEqual(layers[2], extras.tile(1, 48, 46, 6) + b"\xff\xff")
        self.assertEqual(actors, [coin, rear[:8] + pack("<I", 0x115) + rear[12:]])
        self.assertEqual(ctx["stats"]["transferAdjustments"][0]["miniPassages"], 3)
        with self.assertRaisesRegex(ValueError, "original horizontal pipe"):
            extras.adapt_transfers("01-03", 1, ctx, actors)


    @patch.dict(os.environ, {"TWIN_SECRETS": "0"})
    def test_hidden_pipe_keeps_outer_endpoints(self):
        west = extras.tile(77, 255, 45, 4, 2)
        east = extras.tile(78, 259, 45, 5, 2)
        ctx = dict(entrances=[], stats={}, native_layers={1: west + east + b"\xff\xff"})
        actors = [extras.actor(22, 4144, 720, settings=5)]
        extras.adapt_transfers("01-03", 1, ctx, actors)
        adjusted = extras.tile(78, 260, 45, 4, 2)
        self.assertEqual(ctx["native_layers"][1], west + adjusted + b"\xff\xff")
        self.assertEqual(unpack_from("<I", actors[0], 8)[0], 0x020125)

    def test_airship_spent_block_stays_clear_of_mouth(self):
        for stage, kind, x, y in (("04-38", 18, 199, 40), ("06-38", 17, 149, 58)):
            with self.subTest(stage=stage):
                floor = extras.tile(16, x, y, 2, 2)
                layers = {1: floor + extras.tile(kind, x, y) + b"\xff\xff"}
                ctx = dict(entrances=[], stats={}, native_layers=layers)
                extras.adapt_transfers(stage, 1, ctx, [])
                self.assertEqual(layers[1], floor + extras.tile(kind, x - 1, y) + b"\xff\xff")


class SceneSelection(unittest.TestCase):
    def test_derived_models_require_files_and_matching_layers(self):
        for (stock, front, back), model in backgrounds.MODEL_ALIASES.items():
            with self.subTest(model=model, stock=stock, front=front, back=back):
                with patch.object(backgrounds, "OVERRIDES", set()):
                    self.assertEqual(backgrounds.replacement("01-01", stock, front, back), stock)
                with patch.object(backgrounds, "OVERRIDES", {model}):
                    self.assertEqual(backgrounds.replacement("01-01", stock, front, back), model)
                    self.assertEqual(backgrounds.replacement("01-01", stock, front, 0), stock)
                    self.assertEqual(backgrounds.replacement("01-40", stock, front, back), stock)

    def test_name_width(self):
        for name in ("", "hidden\0suffix", "a" * 16, "É"):
            with self.assertRaises(ValueError):
                backgrounds.validate_model(name)


if __name__ == "__main__":
    unittest.main()
