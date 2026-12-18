"""Read a verified, locally extracted Wii RSAR and populate the private sound workspace.

Only offsets, lengths and event names live in the repository. Waveforms, bank
parameters and sequence commands come from the input archive at build time.
"""
import json

import sound
from wii_mesh import u, string, digest

# Sequence span, program operands and 24-bit branch operands. Indexing is
# intentionally explicit. Scanning for opcodes can mistake a note for a jump.
SPANS = {
    "SE_PLY_OTHER_ON": (13, [0], []),
    "SE_PLY_THROW_ICEBALL": (46, [0], []),
    "SE_OBJ_PNGN_ICE_FREEZE": (113, [13, 53, 93], [2, 7]),
    "SE_OBJ_PNGN_ICE_LAND": (12, [0], []),
    "SE_OBJ_PNGN_ICE_SLIDE": (65, [5, 20], [2, 16, 59]),
    "SE_OBJ_PNGN_ICE_THAW": (80, [5, 45], [2]),
    "SE_OBJ_PNGN_ICE_BREAK": (20, [0], []),
    "SE_OBJ_PNGN_ICEBALL_DISAPP": (26, [0], []),
    "SE_PLY_SPIN_ATTACK": (103, [24, 72], [2]),
    "SE_PLY_SPIN_ONCE": (52, [13], []),
    "SE_PLY_PRPL_JUMP": (43, [12, 59, 82], [2, 7]),
    "SE_PLY_PRPL_LETDOWN_SPIN": (18, [0], []),
    "SE_PLY_PRPL_LETDOWN_FAST": (45, [5, 28], [2]),
    "SE_PLY_PRPL_LETDOWN_FAST_LAND": (21, [8], []),
    "SE_PLY_PRPL_FLY": (17, [0], []),
    "SE_PLY_PNGN_SLIP_SEA": (79, [0], [76]),
    "SE_PLY_PNGN_JUMP": (23, [0], []),
    "SE_PLY_PNGN_SWIM": (39, [13, 25], [2]),
    "SE_PLY_SWIM_KICK_PENGUIN": (23, [0], []),
    "SE_PLY_PNGN_SLIP": (54, [0], [38, 51]),
    "SE_PLY_CHANGE_PNGN": (152, [8, 120, 142], [2]),
    "SE_PLY_CHANGE_PRPL": (123, [8, 105], [2]),
    "SE_PLY_CHANGE_BIG": (124, [5, 108], [2, 121]),
    "SE_PLY_ROLLING": (38, [0], []),
    "SE_PLY_HIP_ATTACK": (19, [0], []),
}


def save_json(path, obj):
    path.write_text(json.dumps(obj, indent=2)+"\n", encoding="utf-8")


class Archive:
    def __init__(self, raw):
        self.raw = raw
        assert raw[:4] == b"RSAR"
        self.info = u(raw, 24)+8
        symbols = u(raw, 16)+8
        strings = symbols+u(raw, symbols)
        labels = [string(raw, symbols+u(raw, strings+4+i*4)) for i in range(u(raw, strings))]
        self.events = {labels[u(raw, p)]: (i, p) for i, p in enumerate(self.entries(0))}
        self.files = {}
        for row in self.entries(4):
            if u(raw, row) == 0xffffffff:
                continue
            for entry in self.table(self.ref(row+32)):
                self.files[u(raw, entry)] = (
                    u(raw, row+16)+u(raw, entry+4), u(raw, entry+8),
                    u(raw, row+24)+u(raw, entry+12), u(raw, entry+16)
                )

    def ref(self, entry):
        return self.info + u(self.raw, entry+4)

    def table(self, start):
        return [self.ref(start+4+i*8) for i in range(u(self.raw, start))]

    def entries(self, group):
        return self.table(self.ref(self.info+8*group))

    def event(self, name):
        index, row = self.events[name]
        info = self.ref(row+24)
        file = u(self.raw, row+4)
        start, length, _, _ = self.files[file]
        seq = self.raw[start:start+length]
        assert seq[:4] == b"RSEQ"
        data = u(seq, 16)
        position = u(self.raw, info)
        meta = dict(sound=index, file=file, bank=u(self.raw, info+4),
                    entry=position, position=position, volume=self.raw[row+20],
                    tracks=u(self.raw, info+8))
        return meta, seq[data+u(seq, data+8):]

    def bank(self, bank):
        return self.files[u(self.raw, self.entries(1)[bank]+4)]

    def wave(self, bank, index):
        _, _, start, size = self.bank(bank)
        b = self.raw[start:start+size]
        assert b[:4] == b"RWAR"
        record = u(b, 16) + 12 + 12*index
        offset = u(b, 24) + u(b, record+4)
        wave = b[offset:offset+u(b, record+8)]
        assert wave[:4] == b"RWAV" and u(wave, 8) == len(wave)
        return start+offset, wave

    def instrument(self, bank, number, variant=None):
        start, length, _, _ = self.bank(bank)
        blob = self.raw[start:start+length]
        assert blob[:4] == b"RBNK"
        base = u(blob, 16)+8
        addr = base+u(blob, base+8+number*8)
        if variant is not None:
            assert blob[addr] == 3 and 0 <= variant < 3
            addr = base+u(blob, addr+8+variant*8)
        return u(blob, addr), blob[addr+4:addr+20]


def build_events(archive, dest):
    groups = ("Ice actions", "Suit actions", "Transitions")
    used = {}
    variant_id = 100
    for group in groups:
        folder = dest / group
        folder.mkdir(parents=True)
        cues, programs = {}, {}

        def program(bank, number, slot, variant=None):
            idx, params = archive.instrument(bank, number, variant)
            offset, raw = archive.wave(bank, idx)
            file = f"wave-{idx:03d}.rwav"
            if slot in used:
                assert used[slot] == (idx, params, digest(raw))
                return
            used[slot] = idx, params, digest(raw)
            (folder / file).write_bytes(raw)
            note = dict(wave=idx, file=file, offset=offset, length=len(raw),
                        sha256=digest(raw), parameters=params.hex())
            if group != "Ice actions":
                note.update(bank=bank, program=number)
            programs[slot] = note

        for name in sound.CUES:
            source = ("Transitions" if name in sound.TRANSITION_CUES else
                      "Suit actions" if name in sound.SUIT_CUES else "Ice actions")
            if source != group:
                continue
            voice = name.startswith("SE_VOC_")
            meta, seq = archive.event(name.rsplit("_", 1)[0] if voice else name)
            pos, bank = meta["position"], meta["bank"]
            if group == "Ice actions":
                del meta["entry"]
            if voice:
                variation = int(name[-1])
                assert seq[pos] == 0x81 and seq[pos+2] == 0x89
                number = seq[pos+1]
                program(bank, number, variant_id, variation)
                key = used[variant_id][1][8]
                data = bytes([0x81, variant_id, key, 0x7f, 0, 0xff])
                meta.update(tracks=1, commands=data.hex(), patches=[0], relocs=[], variant=variation)
                variant_id += 1
            else:
                span, patches, relocs = SPANS[name]
                if name == "SE_PLY_PNGN_SLIP":
                    assert seq[pos] == 0x89
                    pos = int.from_bytes(seq[pos+1:pos+4], "big")
                    meta["position"] = pos
                data = bytearray(seq[pos:pos+span])
                if name == "SE_PLY_PRPL_JUMP":
                    # Move both shared secondary tracks into the cue before
                    # the 3DS converter rewrites branches and program IDs.
                    for k, start, end in ((2, 0x85b, 0x880), (7, 0x880, 0x89c)):
                        assert int.from_bytes(data[k:k+3], "big") == start
                        data[k:k+3] = (pos+len(data)).to_bytes(3, "big")
                        data += seq[start:end]
                for k in patches:
                    assert data[k] == 0x81
                    number = data[k+1]
                    program(bank, number, number)
                for k in relocs:
                    assert pos <= int.from_bytes(data[k:k+3], "big") < pos+len(data)
                meta.update(commands=data.hex(), patches=patches, relocs=relocs)
            cues[name] = meta
        save_json(folder / "actions.json", dict(cues=cues, programs=programs))
    assert len(used) == 38 and variant_id == 112


def comparisons(archive, dest):
    """Record Wii references for independent comparisons with the local 3DS bank."""
    events = {}
    for label, gold, length, jumps in (
            ("FOOTNOTE_PNGN", 0x627, 16, [(13, 1727)]),
            ("FOOTNOTE_PNGN_L", 0x637, 27, [(20, 1695), (24, 1727)]),
            ("LAND_PNGN", 0xb20, 19, []), ("WATER_DOKAN_IN_OUT", 0x13b4, 82, []),
            ("DOKAN_IN_OUT", 0x1805, 14, [])):
        name = "SE_PLY_" + label
        meta, seq = archive.event(name)
        start = meta["position"]
        code = seq[start:start+length]
        native = bytearray(code)
        item = dict(wii_event=meta["sound"], source_file=meta["file"], wii_position=start,
                    volume=meta["volume"], wii_commands=code.hex(), gold_file=130,
                    gold_position=gold, targets=[])
        for k, target in jumps:
            wii = int.from_bytes(code[k:k+3], "big")
            native[k:k+3] = target.to_bytes(3, "big")
            item["targets"].append(dict(position=k, wii=wii, gold=target, commands=seq[wii:wii+16].hex()))
        if label == "DOKAN_IN_OUT":
            item["instrument"] = dict(position=3, gold=90, wii=2)
            native[3] = 90
        item["gold_commands"] = native.hex()
        events[name] = item
    waves = []
    for bank, first, gold, count in ((8, 47, 24, 1), (8, 55, 32, 3), (8, 116, 105, 1),
                                    (13, 518, 242, 7), (12, 638, 143, 7)):
        for w in range(first, first+count):
            _, raw = archive.wave(bank, w)
            rate, _, _, _, params, payload = sound.audio(raw)
            waves.append(dict(bank=bank, wii_wave=w, gold_wave=gold+w-first, rate=rate,
                              rwav_sha256=digest(raw), dsp_bytes=len(payload),
                              dsp_sha256=digest(payload), coefficients_sha256=digest(params[:32])))
    save_json(dest / "Transitions/matched.json", dict(events=events, waves=waves))


def export(raw, destination):
    archive = Archive(raw)
    build_events(archive, destination)
    originals = destination / "Wii originals"
    originals.mkdir()
    for i in range(638, 645):
        name = "SE_VOC_MA_MOTIAGE" if i < 641 else "SE_VOC_MA_NAGERU"
        (originals / f"{name}_{i}.rwav").write_bytes(archive.wave(12, i)[1])
    (originals / "SE_PLY_OTHER_ON_110.rwav").write_bytes(archive.wave(8, 110)[1])
    comparisons(archive, destination)
