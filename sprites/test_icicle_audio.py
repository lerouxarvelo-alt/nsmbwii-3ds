"""Exercise the original icicle branch layouts and the CSEQ 127/128 boundary."""
import ambient_audio as ambient
from ambient_audio import mixer


def selectors(cue, indexes):
    commands = bytearray.fromhex(cue["commands"])
    for k in cue["patches"]:
        assert commands[k] == 0x81
        commands[k+1] = indexes[commands[k+1]]
    return commands


def test_wide():
    # Two program choices straddle 127. The last branch is backward.
    data = bytes.fromhex("88 01 00 01 07 81 70 81 71 89 00 01 07 ff")
    cue = dict(position=0x100, commands=data.hex(), patches=[5, 7], relocs=[2, 10])
    for lo, hi in ((100, 127), (127, 128), (128, 129), (163, 167), (254, 255)):
        widened, table = mixer.widen_programs([cue], {0x70: lo, 0x71: hi})
        event = widened[0]
        code = selectors(event, table)
        assert len(code) == len(data)+(lo >= 128)+(hi >= 128)
        for patch, expected in zip(event["patches"], (lo, hi)):
            value = code[patch+1]
            if value & 128:
                value = ((value & 127) << 7) | code[patch+2]
            assert value == expected
        for ref in event["relocs"]:
            assert int.from_bytes(code[ref:ref+3], "big") == 0x100 + event["patches"][1]
        assert data.hex() == cue["commands"]


def test_original():
    archive = mixer.wii_audio.Archive(mixer.WII_SOUND.read_bytes())
    names = {v[0]: k for k, v in archive.events.items()}
    found = []
    for event in ambient.EVENTS:
        if event.index not in (729, 730, 731, 732):
            continue
        meta, sequence = archive.event(names[event.index])
        assert names[event.index].startswith("SE_OBJ_ICICLE_")
        cue = ambient.compile_event(archive, event, meta, sequence, lambda *args: 150)
        widened, table = mixer.widen_programs([cue], {150: 167})
        after = widened[0]
        code = selectors(after, table)
        for patch in after["patches"]:
            assert code[patch:patch+3] == bytes((0x81, 0x81, 39))
        for ref, new in zip(cue["relocs"], after["relocs"]):
            src = bytes.fromhex(cue["commands"])
            old_off = int.from_bytes(src[ref:ref+3], "big") - meta["position"]
            new_off = int.from_bytes(code[new:new+3], "big") - meta["position"]
            assert new_off == old_off + sum(p < old_off for p in cue["patches"])
            assert src[old_off] == code[new_off]
        found.append(event.index)
    assert found == [729, 730, 731, 732]


if __name__ == "__main__":
    test_wide()
    test_original()
    print("Verified CSEQ width changes, jump targets and all four Wii icicle scores")
