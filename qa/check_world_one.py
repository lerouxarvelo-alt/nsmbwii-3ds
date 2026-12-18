"""Audit the recorded World 1 route without touching the emulator or an SD card.

This checks the route's actual input lengths and optionally its journal copies.
Clearing a route says nothing about other exits or pixel-level fidelity.
"""
import argparse
import json
import re
import struct
from pathlib import Path

from replay import TITLE, inputs, inspect_save, need, sha

TRACES = Path(__file__).resolve().parent / "world-one"
LENGTHS = {
    "clear": 93067, "clear-swim": 94929, "clear-alt": 95225, "retry-after-castle": 2476, "opening": 6437, "restart": 1390,
    "castle-loss": 2277, "castle-retry": 3365,
    "patrols": 27363, "retry": 4747, "secret": 14569, "hunt": 5330,
    "rescue": 9153, "star": 4054, "continue": 3374,
    "red-sites": 9760, "star-sites": 5900, "hunt-equipped": 5330,
    "moving-cap": 3729, "rescue-2": 6924, "rescue-3": 5534,
    "rescue-5": 5666, "rescue-6": 5246,
}
ROUTE = (
    ("first", 1), ("cave", 2), ("saddle", 3), ("tower", 22),
    ("reef", 4), ("contact", 4), ("garden", 5), ("wheel", 6), ("castle", 24),
)
BANK = 5480


def traces(root=TRACES):
    out = {}
    for name, wanted in LENGTHS.items():
        data = (root / (name + ".txt")).read_bytes()
        moves, names, count = inputs(data.decode())
        need(count == wanted, f"{name}: expected {wanted} ticks, got {count}")
        if name == "clear":
            need(list(names.values()) == ["start", *[s for s, _ in ROUTE]],
                 "Missing or misplaced progress marker")
            need(names.get(count) == "castle", "Last input does not test the castle cap")
        out[name] = dict(ticks=count, moves=len(moves), sha256=sha(data))
    return out


def checked(path, node):
    data = path.read_bytes()
    need(len(data) == 2 * BANK, f"{path.name}: expected a v2 journal")
    # inspect_save verifies the headers and both checksums before selection.
    state = inspect_save(data, f"01-{node:02d}")
    need(state["revision"] == 2 and not state["picker"], "Wrong mode or version")
    banks = data[:BANK], data[BANK:]
    seq = lambda b: struct.unpack_from("<I", b, 8)[0]
    need(abs(seq(banks[0]) - seq(banks[1])) == 1, "Expected successive commits")
    b = max(banks, key=seq)
    need(b[16:19] == bytes([1, node, 1]), f"{path.name}: wrong return stop")
    need(not any(b[68:452]), f"{path.name}: progress outside World 1")
    need(not any(b[1836:-4]), f"{path.name}: unexpected second or third file")
    return state, b, sha(data)


def journey(root):
    rows, flags, previous = [], {}, 0
    for tag, node in ROUTE:
        state, block, digest = checked(root / (tag + ".dat"), node)
        need(state["sequence"] > previous, f"{tag}: save did not advance")
        previous = state["sequence"]
        if tag == "contact":
            flags[33] = 1
        else:
            flags[node] = 1 | 4 | 8 | 16
        actual = {i: v for i, v in enumerate(block[20:68]) if v}
        need(flags == actual, f"{tag}: unexpected clears or missing Star Coins {actual}")
        total = sum(1 for mask in actual.values() for bit in (4, 8, 16) if mask & bit)
        rows.append(dict(tag=tag, stop=node, total=total, sha256=digest, **state))
    again, resumed, digest = checked(root / "restart.dat", 24)
    need(again["sequence"] > previous, "Expected a fresh commit on restart")
    need(resumed[12:-4] == block[12:-4], "Restart changed progress or preferences")
    return dict(returns=rows, restart=dict(sha256=digest, **again))


def events(root):
    def read(name):
        raw = (root / (name + ".dat")).read_bytes()
        state = inspect_save(raw, "01-01")
        need(len(raw) == BANK*2 and state["revision"] == 2 and not state["picker"], name)
        b = max((raw[:BANK], raw[BANK:]), key=lambda item: struct.unpack_from("<I", item, 8)[0])
        need(b[16] == 1 and b[18] == 1 and not any(b[68:452]), "Wrong campaign " + name)
        out[name] = dict(sha256=sha(raw), sequence=state["sequence"], stop=b[17],
                         lives=state["lives"], coins=state["coins"],
                         flags={i: v for i, v in enumerate(b[20:68]) if v},
                         items=list(b[452:459]), request=b[516], house=b[525], cooldown=b[488])
        return b

    out = {}
    for name in ("patrols", "retry"):
        b = read(name)
        need(b[53:56] == bytes((1, 1, 1)) and b[452] == 9 and b[488] == 3,
             f"{name}: missing arena, reward or cooldown")
    for stage, lives, house in ((1, 24, 0), (2, 25, 1), (3, 27, 2), (5, 27, 1), (6, 28, 1)):
        name = "rescue" if stage == 1 else f"rescue-{stage}"
        b = read(name)
        need(b[20+stage] == 61 and not b[516] and b[525] == house and out[name]["lives"] == lives,
             f"{name}: missing rescue or unexpected reward")
    for name in ("secret", "hunt", "hunt-equipped"):
        b = read(name)
        need(b[23] == 14 and b[56] == 1 and not b[42] and b[17] == 27,
             f"{name}: secret and cannon path mismatch")
        need(b[40] == (29 if name.startswith("hunt") else 0) and b[47] == 1,
             f"{name}: challenge or regular house mismatch")
    b = read("retry-after-castle")
    need(b[53:56] == bytes((1, 1, 0)) and b[452] == 6 and b[488] == 3 and
         b[44] == 29 and not b[506], "Retry after castle did not pay or clear its queue")
    need(out["hunt"]["items"][4] == 0 and out["hunt-equipped"]["items"][4] == 1,
         "Coin Hunt spent the wrong number of Propeller Mushrooms")
    lost, won = read("castle-loss"), read("castle-retry")
    need(lost[506] == 34 and lost[54] == 0 and lost[452] == 3 and
         out["castle-loss"]["lives"] == 18, "Lost or paid out the pending encounter")
    need(not won[506] and won[54] == 1 and won[452] == 6 and won[488] == 3 and
         out["castle-retry"]["lives"] == 18, "Post-restart reward mismatch")
    for buf in (lost, won):
        need(buf[53] == 1 and buf[55] == 0 and
             all(buf[20 + i] == 29 for i in (1,2,3,4,5,6,22,24)),
             "Post-castle fight disturbed course flags")
    b = read("secret")
    need(list(b[452:459]) == [1,2,2,0,1,0,1], "Missing card rewards")
    b = read("star")
    need(b[48] == 1 and b[458] == 1, "Regular Star house repeated")
    b = read("star-sites")
    need(b[48] == 1 and b[458] == 2 and not b[525], "Two Star houses shared state")
    b = read("red-sites")
    need(b[47] == 1 and not b[525] and sum(b[452:459]) == 11, "Red house state")
    b = read("continue")
    need(not any(b[47:50]) and out["continue"]["lives"] == 5 and
         all(b[20+n] == 29 for n in (1,2,3,22)), "Continue reset the wrong progress")
    return out


def session(root, name):
    """Match a recorded host transcript and the emulator log for one attempt."""
    need(name in LENGTHS, "Unknown trace")
    raw = (root / name / "trace.log").read_bytes()
    console = (root / name / "stdout.log").read_bytes()
    programs = re.findall(rb"Program ID:\s*([0-9a-fA-F]{16})", raw)
    need([x.upper() for x in programs] == [TITLE.encode()], f"{name}: expected one Gold launch")
    need((TITLE + "/code.bin overriding built-in ExeFS file").encode() in raw,
         f"{name}: missing executable overlay")
    # A permissive emulator can finish the fight even after reading from
    # a missing spawn descriptor. A clean journal alone would miss this.
    alerts = [s for s in raw.splitlines() if b"UnmappedAccess" in s or b"<Critical>" in s
              or b"HW.Memory <Error>" in s]
    need(not alerts, f"{name}: {len(alerts)} memory or critical errors in trace.log")
    ticks = [int(v) for v in re.findall(rb"(?m)^READY (\d+) 400x480 ", console)]
    need(ticks and ticks[-1] == LENGTHS[name] and all(a < b for a,b in zip(ticks,ticks[1:])),
         f"{name}: incomplete host transcript")
    need(not re.search(rb"(?im)^(?:load|recall|restore|save 0)\b", console),
         f"{name}: restore or failed checkpoint in transcript")
    return dict(ticks=ticks[-1], memory_or_critical_errors=len(alerts),
                trace_sha256=sha(raw), stdout_sha256=sha(console))


def controls(actual, saved):
    """Capture commands can split a hold. Compare the resulting per-tick controls."""
    for text in (actual, saved):
        need(not re.search(r"\b(?:load|recall|restore)\b", text), "Unexpected restore")
    def buttons(text):
        clean = re.sub(r"\b(?:begin|pic|save)\s+[A-Za-z0-9_-]+\b|\b(?:end|quit)\b", " ", text)
        return [keys for span, keys in inputs(clean)[0] for _ in range(span)]
    need(buttons(actual) == buttons(saved), "Controller input differs from saved route")


def sessions(root):
    names = sorted(p.name for p in root.iterdir() if p.is_dir())
    need({"patrols", "retry", "retry-after-castle", "castle-loss", "castle-retry"} <= set(names),
         "Include all patrol, ground-pound and post-castle logs")
    expected = set(LENGTHS) - {"clear-alt", "clear-swim"}
    need(set(names) == expected, f"Unexpected or missing transcripts: {set(names) ^ expected}")
    out = {}
    for name in names:
        log = session(root, name)
        recorded = (root / name / "commands.txt").read_bytes()
        controls(recorded.decode(), (TRACES / (name + ".txt")).read_text())
        out[name] = dict(log, commands_sha256=sha(recorded))
    return out


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--journals", type=Path, help="cloned, isolated QA journals only")
    cli.add_argument("--events", type=Path, help="cloned event results for the recorded routes")
    cli.add_argument("--sessions", type=Path, help="host and Azahar log pairs by input name")
    args = cli.parse_args()
    result = dict(controller=traces())
    if args.journals:
        result.update(journey(args.journals))
    if args.events:
        result["events"] = events(args.events)
    if args.sessions:
        result["sessions"] = sessions(args.sessions)
    if args.journals and args.events:
        final = result["returns"][-1]
        lost = result["events"]["castle-loss"]
        need(lost["lives"] == final["lives"]-1 and lost["coins"] == final["coins"],
             "After the castle the loss must cost exactly one life")
        need(result["events"]["castle-retry"]["sequence"] > lost["sequence"],
             "The saved retry must be a new commit")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
