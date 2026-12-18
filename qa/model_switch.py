"""Check USA Gold intro resources after visiting the Wii campaign.

Make an isolated QA profile with replay.stage_profile and an empty Gold slot.
Use --inputs to print the controls for a given fixture. Pass the resulting
goldIntro.sav to this script. Optional --control compares a clean run's exact
model list. --debug-route checks the event log of a diagnostic build.
"""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
import struct

from replay import inputs, need, unpack_state


# Run each case in its own copy of an isolated profile. The only saved
# snapshot is at New Game +500, when Gold has loaded the full cast.
CASES = {
    "direct": dict(stage="01-01", fixture="route", picker=False, form=1),
    "tower": dict(stage="01-22", fixture="route", picker=False, form=3),
    "swim": dict(stage="01-04", fixture="route", picker=False, form=0),
    "reload": dict(stage="01-01", fixture="route", picker=False, form=1),
}
STAGES = {"direct": [], "tower": [278], "swim": [260, 260], "reload": [257, 258, 258, 259, 278]}
INTRO = """Bird Bird1 ef_fireballboss_demo effect010 effect030 iggy koopa_clown
larry lemmy lg_normal lg_tail lg_tail_body ludwig morton mr_normal mr_tail
mr_tail_body peach roy sound010 sound020 sound030 title_logo_ge wendy""".split()
SCENE = ("Demo_obj_nohara_jimen", "Demo_obj_castle_terrace")


def controls(case):
    start = "512 5D 11 6A 132 8A 350"
    leave = "7S 36 5D 10 6A 50 6R 6 6A 420"
    gold = "7B 340 5U 10 6A 143 8A 500 pic goldIntro save goldIntro"
    body = {
        "direct": "",
        "tower": f"8A 370 45 {leave}",
        "swim": (
            "8A 364 47RX 23RXA 43RX 126RX 176 pic reef "
            "7RXA 24RX 7RXA 24RX 7RXA 24RX 7RXA 24RX "
            f"5RXA pic plants {leave}"
        ),
        "reload": (
            f"8A 420 pic meadow {leave} 22R 110 8A 390 pic caveEntry "
            f"118R 55 65 {leave} 8A 370 pic caveReload "
            "87RX 60RD 39RX 3RA 12R 21 62D 182 80 pic underwaterfall "
            f"{leave} 22R 110 8A 420 pic grove {leave} "
            f"22R 110 8A 420 pic tower {leave}"
        ),
    }
    sequence = " ".join((start, body[case], gold))
    inputs(sequence)
    return sequence


def resident_models(raw):
    # See replay.position for the common anchors. Require the owner's vtable,
    # inline SafeString buffer, two identical non-null CGFX pointers and
    # loaded state. Text in file caches and old free blocks is insufficient.
    words = lambda *a: struct.pack("<" + "I" * len(a), *a)
    loc = raw.find(words(0x5D198C, 0x4EB888))
    need(loc >= 0, "Incompatible data layout")
    static = loc - 0x61E0F4

    def ptr(at):
        need(0 <= at <= len(raw) - 4, "Pointer outside snapshot")
        return struct.unpack_from("<I", raw, at)[0]

    base = ptr(static + 0x5E74B8)
    need(0x14000000 <= base < 0x20000000, "Incompatible heap")
    anchor = raw.find(words(0x5D1B20, base + 0x1C, 32))
    need(anchor >= 0, "Missing heap anchor")
    heap = anchor - base - 0x10
    models = []
    for m in re.finditer(b"Model/", raw):
        q = m.start()
        obj = q - 0x78
        if not (0x14000000 <= obj - heap < 0x1C000000 and
                0 <= obj <= len(raw) - 0x1B4):
            continue
        if (ptr(q - 8) != q - heap or ptr(obj) != 0x59E204 or
                ptr(obj + 4) == 0 or ptr(obj + 4) != ptr(obj + 8) or
                raw[obj + 0x1B0] != 3):
            continue
        name = raw[q:q + 160].split(b"\0", 1)[0]
        if name.endswith(b".bcres"):
            models.append(name.decode("ascii"))
    need(models, "No loaded USA Gold model handles")
    return Counter(models)


def check(raw, case, control=None, diagnostic=False):
    models = resident_models(raw)
    required = Counter(f"Model/Demo/{k}.bcres" for k in INTRO)
    required.update(f"Model/Map_obj/{k}.bcres" for k in SCENE)
    if control is not None:
        expected = resident_models(control)
        need(not required - expected, "Control lacks required Gold demo assets")
    else:
        expected = required
    missing = sorted((expected - models).elements())
    extra = sorted((models - expected).elements()) if control is not None else []
    prefixes = ("Model/Map_obj/WiiReef",) + tuple(
        "Model/Item/" + prefix for prefix in ("Frost", "Twin", "Wii", "WheelIce")
    )
    retained = sorted(k for k in models if k.startswith(prefixes))
    need(not (missing or extra or retained), f"missing={missing}, extra={extra}, retained={retained}")
    if diagnostic:
        events = []
        for m in re.finditer(b"LOGW", raw):
            if m.start() > len(raw) - 48:
                continue
            n, name, k = struct.unpack_from("<I24sI", raw, m.start() + 4)
            if 0 < n < 1000000:
                events.append((n, name.rstrip(b"\0"), k))
        events.sort()
        stages = [k for _, tag, k in events if tag == b"course"]
        need(stages == STAGES[case], "Unexpected course history " + str(stages))
        last = [k for _, tag, k in events if tag == b"campaign"]
        need(last and last[-1] == 0, "Expected a transition to Gold")
    return dict(case=case, frame=inputs(controls(case))[2], models=sum(models.values()),
                intro=len(INTRO), matching_control=control is not None,
                checked_events=diagnostic)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("case", choices=CASES)
    p.add_argument("state", type=Path, nargs="?")
    p.add_argument("--control", type=Path)
    p.add_argument("--debug-route", action="store_true")
    p.add_argument("--inputs", action="store_true")
    args = p.parse_args()
    if args.inputs:
        print(json.dumps(dict(profile=CASES[args.case], controls=controls(args.case))))
        return
    if not args.state:
        p.error("A snapshot is required unless --inputs is used")
    control = unpack_state(args.control) if args.control else None
    print(json.dumps(check(unpack_state(args.state), args.case, control, args.debug_route)))


if __name__ == "__main__":
    main()
