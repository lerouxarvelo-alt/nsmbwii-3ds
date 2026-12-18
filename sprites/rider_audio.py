"""Add original mount events to the private Gold sound archive.

This extends a private instance of the existing power-up compiler. The shared
compiler, original files, public event IDs and all previous mod IDs stay fixed.
The sound parameters and DSP frames always come from local input archives.
"""
import argparse
import importlib.util
import struct
import sys
import tempfile
from pathlib import Path

if __package__:
    from .rider_config import GOLD, OUTPUT, TOOLS, WII_SOUND
else:
    from rider_config import GOLD, OUTPUT, TOOLS, WII_SOUND

sys.dont_write_bytecode = True
sys.path.insert(0, str(TOOLS))
try:
    import wii_audio
    from wii_mesh import digest, u
finally:
    sys.path.pop(0)

WII_SHA256 = "88df0066f72e2dc15428b7ffd942a3ab8bc04818262a12200cce6c85de3b67b7"
FIRST_NEW = 0x010004D8

# Original RWSD names. The damage event is spelled VCO in the archive.
VOICES = {
    "Board": "SE_VOC_YS_YOSHI",
    "Gulp": "SE_VOC_YS_GOKUN",
    "Spit": "SE_VOC_YS_ATTACK",
    "Hit": "SE_VCO_YS_DAMAGE",
    "Eat": "SE_VOC_YS_EAT",
}
# The Wii scores also exist in Gold's CSEQ 130. Validate the notes
# and fix up the sole embedded branch for each relocated loop.
RESIDENT = {
    "Flutter": ("YOSHI_FJUMP", 0x17CE, 19, 15),
    "Tongue": ("YOSHI_TONGUE", 0x175C, 70, 0),
    "Catch": ("YOSHI_TONGUE_HIT", 0x17A2, 23, 0),
    "Wall": ("YOSHI_HIT_WALL", 0x17B9, 15, 0),
    "Step": ("FOOTNOTE_YOSHI", 0x06AF, 8, 5),
    "StepL": ("FOOTNOTE_YOSHI_L", 0x06B7, 8, 5),
    "GroundOff": ("BREAK_FREE_YOSHI", 0x17E1, 30, 0),
}


def compiler_copy():
    spec = importlib.util.spec_from_file_location("rider_sound", TOOLS / "sound.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def sound_rows(compiler, data):
    info = compiler.u(data, 36) + 8
    return compiler.table(data, info + compiler.u(data, info + 4))


def resident(compiler, data, archive):
    """Check the retained CSEQ rather than assuming its filename and offsets."""
    read = compiler.u
    info, files = read(data, 36) + 8, read(data, 48) + 8
    entries = compiler.table(data, info + read(data, info + 4 + 8 * 6))
    entry = compiler.at(data, entries[130])
    start = files + read(data, entry + 4)
    sequence = data[start:start + read(data, entry + 8)]
    compiler.check(sequence[:4] == b"CSEQ", "Missing Gold player CSEQ")
    notes = sequence[read(sequence, 24) + 8:]
    result = []
    for label, (suffix, offset, size, branch) in RESIDENT.items():
        name = "SE_PLY_" + suffix
        meta, score = archive.event(name)
        pos = meta["position"]
        code = bytearray(score[pos:pos + size])
        if branch:
            target = int.from_bytes(code[branch:branch + 3], "big") + offset - pos
            code[branch:branch + 3] = target.to_bytes(3, "big")
        compiler.check(code == notes[offset:offset + size], "Different score for " + name)
        result.append((label, offset, meta["volume"]))
    return tuple(result)


def wave_voice(archive, name):
    """Read the single-note WSD, including pitch and performance parameters."""
    index, row = archive.events[name]
    file = u(archive.raw, row + 4)
    event = u(archive.raw, archive.ref(row + 24))
    start, length, waves, _ = archive.files[file]
    data = archive.raw[start:start + length]
    if data[:4] != b"RWSD" or waves != archive.bank(8)[2]:
        raise ValueError("Unexpected voice archive for " + name)
    base = u(data, 16) + 8
    item = base + u(data, base + 8 + 8 * event)
    player = base + u(data, item + 4)
    notes = base + u(data, item + 20)
    if u(data, notes) != 1:
        raise ValueError("Expected a single-note voice")
    note = base + u(data, notes + 8)
    wave = u(data, note)
    params = bytearray(data[note + 4:note + 20])
    pitch = struct.unpack_from(">f", data, player)[0]
    pitch *= struct.unpack_from(">f", params, 12)[0]
    struct.pack_into(">f", params, 12, pitch)
    meta = dict(sound=index, position=0, volume=archive.raw[row + 20], tracks=1)
    return meta, wave, bytes(params)


def find_gold_wave(compiler, original, raw):
    """Reuse a Gold wave only when payload, rate and decoder state match."""
    rate, loop, _, frames, params, payload = compiler.audio(raw)
    offset = original.find(payload) - 0xE0
    if offset < 0 or loop:
        return None
    wave = original[offset:]
    if (wave[:4] != b"CWAV" or wave[124:162] != params[:38] or
        compiler.u(wave, 76) != rate or compiler.u(wave, 84) not in (frames, frames + 1)):
        return None
    war = original.rfind(b"CWAR", 0, offset)
    if war < 0 or compiler.u(original, war + 72) != 762:
        return None
    start = war + compiler.u(original, war + 36) + 8
    return next((i for i in range(762)
                 if start + compiler.u(original, war + 80 + 12 * i) == offset), None)


def additions(compiler, original, archive, dest, mount=True, extra=None):
    """Supply only new programs, using spare one-byte compiler keys."""
    cues, programs = {}, {}

    def program(bank, wave, params):
        slot = 120 + len(programs)
        if slot > 255:
            raise ValueError("Too many additional programs")
        offset, raw = archive.wave(bank, wave)
        path = dest / f"program-{slot}.rwav"
        path.write_bytes(raw)
        programs[str(slot)] = dict(wave=wave, offset=offset, length=len(raw), path=path,
                                   parameters=params.hex(), sha256=digest(raw))
        existing = find_gold_wave(compiler, original, raw)
        if existing is not None:
            compiler.SLIDE_WAVES[slot] = existing
        return slot

    def single(label, meta, bank, wave, params):
        slot = program(bank, wave, params)
        # One note at the original root key. The WSD gain and pitch live
        # in the event and instrument, so they are applied exactly once.
        code = bytes((0x81, slot, params[8], 127, 0, 255))
        cues[label] = dict(meta, commands=code.hex(), patches=[0], relocs=[])

    if not mount:
        if extra:
            extra(archive, cues, program)
        return cues, programs

    for label, suffix, size, change, targets in (
            ("Pop", "APPEAR", 56, 3, [52]), ("Hatch", "BREAK", 47, 2, [])):
        meta, seq = archive.event("SE_PLY_YOSHI_EGG_" + suffix)
        pos = meta["position"]
        if label == "Pop":
            compiler.check(seq[pos] == 0x89, "Expected a shared egg score")
            pos = int.from_bytes(seq[pos + 1:pos + 4], "big")
        code = bytearray(seq[pos:pos + size])
        compiler.check(code[change] == 0x81 and code[-1] == 255, "Unknown egg score")
        bank = meta["bank"]
        code[change + 1] = program(bank, *archive.instrument(bank, code[change + 1]))
        cues[label] = dict(meta, position=pos, commands=code.hex(), patches=[change], relocs=targets)

    for label, name in VOICES.items():
        meta, wave, params = wave_voice(archive, name)
        single(label, meta, 8, wave, params)

    for who, tag in (("Mario", "MA"), ("Luigi", "LU")):
        meta, seq = archive.event("SE_VOC_" + tag + "_YOSHI_JUMP")
        pos, bank = meta["position"], meta["bank"]
        compiler.check(seq[pos] == 0x81, "Missing rider jump program")
        for variant in range(3):
            wave, params = archive.instrument(bank, seq[pos + 1], variant)
            single(who + str(variant), meta, bank, wave, params)
    # The fruit count plays a two-track phrase transposed on each
    # berry. Each phrase calls two score fragments before its entry.
    # Copy those fragments locally and relocate every call and branch.
    bank = 10
    bell = program(bank, *archive.instrument(bank, 26))
    harmony = program(bank, *archive.instrument(bank, 54))
    for number in range(1, 6):
        suffix = "" if number == 1 else "_" + str(number)
        meta, seq = archive.event("SE_PLY_YOSHI_EAT_NUT" + suffix)
        pos = meta["position"]
        compiler.check(meta["bank"] == bank and meta["tracks"] == 3, "Unexpected fruit score")
        stop = pos + (15 if number == 1 else 19 if number < 5 else 90)
        if number == 5:
            shared = 0xF4B
            changes = [7, stop - pos]
            targets = [2, 20, 26, 32, 86]
        else:
            shared = 0xF18
            changes = [stop - pos, stop - pos + 0x33]
            targets = [2, 6, 11] if number == 1 else [2, 8, 15]
            targets += [stop - pos + off for off in (13, 19, 25)]
        code = bytearray(seq[pos:stop] + seq[shared:0xF75])
        for change, slot in zip(changes, (bell, harmony)):
            compiler.check(code[change] == 0x81, "Unexpected fruit program change")
            code[change + 1] = slot
        for k in targets:
            old = int.from_bytes(code[k:k + 3], "big")
            target = stop + old - shared if shared <= old < 0xF75 else old
            compiler.check(pos <= target < pos + len(code), "External fruit score branch")
            code[k:k + 3] = target.to_bytes(3, "big")
        cues["Berry" + str(number)] = dict(meta, commands=code.hex(), patches=changes, relocs=targets)

    meta, score = archive.event("SE_PLY_YOSHI_LAY_EGG")
    start = meta["position"]
    code = bytearray(score[start:start + 33])
    compiler.check(code[:2] == bytes((0x81, 27)) and code[-1] == 255, "Unexpected reward egg score")
    code[1] = program(bank, *archive.instrument(bank, 27))
    cues["Reward"] = dict(meta, commands=code.hex(), patches=[0], relocs=[])
    if extra:
        extra(archive, cues, program)
    return cues, programs


def intern_programs(retained, programs, cues):
    """Keep existing instrument numbers. Merge only bit-identical new voices.

    The CBNK writer consumes the sample payload, envelope, pitch and note
    settings below. Wii bank IDs and per-cue volume or track routing stay
    independent. Bytes outside these ranges never enter the target bank.
    """
    def key(entry):
        params = bytes.fromhex(entry['parameters'])
        if len(params) != 16:
            raise ValueError('Unexpected Wii instrument parameter size')
        return (entry['sha256'], params[:4], params[8:11], params[12:16])

    seen = {}
    for label, entry in retained.items():
        seen.setdefault(key(entry), int(label))
    canonical = {}
    remap = {}
    for label, entry in programs.items():
        slot = int(label)
        target = seen.setdefault(key(entry), slot)
        if target == slot:
            canonical[label] = entry
        remap[slot] = target
    if 9 + len(retained) + len(canonical) > 256:
        raise ValueError('Additional voices require a second sound bank')
    for name, cue in cues.items():
        data = bytearray.fromhex(cue['commands'])
        for index in cue['patches']:
            if index < 0 or index+1 >= len(data) or data[index] != 0x81:
                raise ValueError('Unrecognized program command in ' + name)
            data[index+1] = remap[data[index+1]]
        cue['commands'] = data.hex()
    return canonical


def widen_programs(cues, indices):
    """Encode CSEQ instrument selectors and rebase every internal branch.

    The common packer still replaces the first byte using its logical
    instrument key. A selector >=128 adds a second VLQ digit immediately
    after that byte. Shifts are calculated in the original address space,
    including forward track starts and backward loops over a changed patch.
    """
    if max(indices.values(), default=0) < 128:
        return cues, indices
    if any(i < 0 or i > 255 for i in indices.values()):
        raise ValueError("CSEQ program outside the tested common bank range")
    prefix = {k: (0x80 | (i >> 7)) if i >= 128 else i for k, i in indices.items()}
    adjusted = []
    for cue in cues:
        code = bytearray.fromhex(cue["commands"])
        extra = {}
        for patch in cue["patches"]:
            if not 0 <= patch < len(code)-1 or code[patch] != 0x81:
                raise ValueError("Invalid CSEQ program offset")
            i = indices[code[patch+1]]
            if i >= 128:
                extra[patch+2] = i & 127
        if not extra:
            adjusted.append(cue)
            continue

        def relocate(index):
            return index + sum(p <= index for p in extra)

        source = cue["position"]
        for ref in cue["relocs"]:
            if not 0 < ref <= len(code)-3 or any(ref <= p < ref+3 for p in extra):
                raise ValueError("Invalid CSEQ branch operand")
            target = int.from_bytes(code[ref:ref+3], "big") - source
            if not 0 <= target < len(code):
                raise ValueError("Nonlocal CSEQ branch")
            code[ref:ref+3] = (source + relocate(target)).to_bytes(3, "big")
        for p in sorted(extra, reverse=True):
            code.insert(p, extra[p])
        adjusted.append(dict(cue, commands=code.hex(),
                             patches=list(map(relocate, cue["patches"])),
                             relocs=list(map(relocate, cue["relocs"]))))
    return adjusted, prefix


def make(original, raw, directory, mount=True, extra=None):
    if digest(raw) != WII_SHA256:
        raise ValueError("Expected the matching Wii wii_mj2d_sound.brsar")
    compiler = compiler_copy()
    source = directory / "base"
    wii_audio.export(raw, source)
    archive = wii_audio.Archive(raw)
    baseline = compiler.make(original, source)
    before = sound_rows(compiler, baseline)
    if len(before) != (FIRST_NEW & 0xFFFFFF):
        raise ValueError("Power-ups sound ID range changed")
    metadata = compiler.sources(source)
    cues, programs = additions(compiler, original, archive, directory, mount, extra)
    retained = resident(compiler, original, archive) if mount else ()
    compiler.check(not set(programs).intersection(metadata["programs"]), "Conflicting sound keys")
    programs = intern_programs(metadata["programs"], programs, cues)
    metadata["programs"].update(programs)
    metadata["cues"].update(cues)
    compiler.sources = lambda _: metadata
    first = len(before) - 1 - len(compiler.RESIDENT)
    old_resident = len(compiler.RESIDENT)
    pack_sequence = compiler.extend_sequence
    compiler.extend_sequence = lambda seq, events, slots: pack_sequence(
        seq, *widen_programs(events, slots))
    compiler.CUES += tuple(cues)
    compiler.RESIDENT += retained
    result = compiler.make(original, source)
    rows = sound_rows(compiler, result)
    stop = first + len(cues)
    special = stop + old_resident
    new_rows = (rows[first:first + 13] + rows[special:-1] + rows[first + 13:stop]
                if mount else rows[first:stop])

    # sound.make appends ordinary cues, then resident cues, then the quiet
    # volley. Keep the original 41 add-on IDs by grouping our events last.
    order = rows[stop:special] + [rows[-1]] + new_rows
    data = [result[pos:pos + 100] for pos in order]
    for pos, event in zip(rows[first:], data):
        result[pos:pos + 100] = event
    names = (tuple(cues)[:13] + tuple(RESIDENT) + tuple(cues)[13:]
             if mount else tuple(cues))
    for j, label in enumerate(names):
        pos = rows[len(before) + j]
        if label.startswith(("Luigi", "Mario")):
            group = 9 if label.startswith("Luigi") else 8
            compiler.put(result, pos + 4, 0x04000000 + group)
    for p, q in zip(before, rows):
        if result[q:q + 100] != baseline[p:p + 100]:
            raise ValueError("The extension modified an earlier sound event")
    compiler.check(len(rows) == len(before) + len(names), "Broken event table")
    return result, names


def mount_header(names):
    header = ["#pragma once", "namespace riding { namespace sound {", "enum : unsigned {"]
    header += [f"    {n}=0x{FIRST_NEW + j:08X}," for j, n in enumerate(names)]
    header += ["};", "} }", ""]
    return "\n".join(header).encode()


def build(output=OUTPUT, original=GOLD / "Sound" / "BigRedSound.bcsar", sound=WII_SOUND):
    output = Path(output)
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as tmp:
        data, names = make(Path(original).read_bytes(), Path(sound).read_bytes(), Path(tmp))
    for name, binary in (("BigRedSound.bcsar", data), ("WiiRiderSounds.hpp", mount_header(names))):
        temporary = output / (name + ".tmp")
        temporary.write_bytes(binary)
        temporary.replace(output / name)
    print("Verified", FIRST_NEW & 0xFFFFFF, "previous event records and added", len(names), "mount cues")
    print("Sound archive", len(data), "bytes", digest(data))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=OUTPUT)
    parser.add_argument("--gold", type=Path, default=GOLD / "Sound" / "BigRedSound.bcsar")
    parser.add_argument("--wii", type=Path, default=WII_SOUND)
    args = parser.parse_args()
    build(args.output, args.gold, args.wii)
