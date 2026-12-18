"""Run stage scripts in isolated profiles, with optional in-process forks.

The signed-off unit is one simulation, not an entire course or a port.
The supplied profile template, game, build and installed save stay read-only.
"""
import argparse
import csv
import hashlib
import json
import math
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path
from threading import Timer

from first_fixture import new_file
from route_fixture import fixture

HERE = Path(__file__).resolve().parent
TITLE = "0004000000137E00"
WORD = re.compile(r"([1-9][0-9]{0,5})([BYsSUDLRAXqrzt]*)\Z")
SAFE = re.compile(r"[A-Za-z0-9_\-]{1,72}\Z")
STAGE = re.compile(r"0[1-9]-(0[1-9]|[1-3]\d|4[0-7])\Z")
SAVE = "NSMB2-WiiSave.dat"
HEX = re.compile("[0-9a-f]{64}\\Z")


def need(cond, msg):
    if not cond:
        raise ValueError(msg)


def sha(b):
    return hashlib.sha256(b).hexdigest()


def filehash(path):
    h = hashlib.sha256()
    with path.open("rb") as src:
        for chunk in iter(lambda: src.read(1048576), b""):
            h.update(chunk)
    return h.hexdigest()


def verify_build(root):
    manifest = json.loads((root/"build.json").read_text())
    files = manifest["sha256"]
    need(manifest["title"] == TITLE and {"code.bin","exheader.bin"} <= files.keys(), "Wrong build or title")
    real = set()
    for f in root.rglob("*"):
        need(not f.is_symlink(), "Symlink in overlay")
        if f.is_file() and f != root/"build.json":
            real.add(f.relative_to(root).as_posix())
    need(real == set(files), "Unexpected or missing overlay files")
    for rel, digest in files.items():
        need(HEX.fullmatch(digest) and filehash(root/rel) == digest, "Changed build file " + rel)
    return sha(json.dumps(files,sort_keys=True).encode())


def inputs(text):
    """Validate saved controls. Imported snapshot commands never touch disk."""
    text = text.strip()
    if STAGE.fullmatch(text.split()[0]):
        text = text.split("\n", 1)[1]
    it = iter(text.split())
    moves, shots, frame = [], {}, 0
    for token in it:
        if token in ("pic","save"):
            tag = next(it, "")
            need(SAFE.fullmatch(tag), "Missing or unsafe marker")
            if token == "pic":
                shots[frame] = tag
            continue
        if token == "tap":
            x, y = int(next(it,"-1")), int(next(it,"-1"))
            need(0 <= x < 320 and 0 <= y < 240, "Invalid touch")
            moves.append((9, f"tap {x} {y}"))
            frame += 9
            continue
        m = WORD.fullmatch(token)
        need(m and int(m[1]) <= 60000, "Unknown input " + token)
        frames, buttons = int(m[1]), m[2]
        frame += frames
        moves.append((frames, buttons))
    need(0 < frame <= 250000, "Missing or excessive inputs")
    return moves, shots, frame


def segment(moves, start, end):
    """Slice on absolute input frames. Do not invent half a touch."""
    need(0 <= start < end, "Invalid frame window")
    stream, frame = [], 0
    for n, key in moves:
        lo, hi = max(start, frame), min(end, frame+n)
        frame += n
        if hi <= lo:
            continue
        if key.startswith("tap "):
            need(hi-lo == n, "Cannot cut a touch")
            stream.append(key)
        else:
            stream.append(str(hi-lo)+key)
        if frame >= end:
            break
    need(frame >= end, "Route ends before requested frame")
    return " ".join(stream)


def legacy(w, s, form, native, red, allow):
    # Historical scripts start with an unplayed stage and patrols disabled.
    slot = bytearray(524*3)
    slot[:3] = bytes((w,s,1))
    slot[4:436] = bytes([31])*432
    for i in range(9):
        slot[4 + 48*i + 36] = 0
    slot[4 + 48*(w-1) + s] = 0
    slot[436:448] = bytes([4])*12
    slot[448:452] = bytes((form,0,2 if form else native,9))
    struct.pack_into("<IHB",slot,452,11111,12,34)
    slot[460+w], slot[470] = s, red

    def bank(seq):
        raw = struct.pack("<4I",0x57425232,1,seq,0 if allow else 2)+slot
        return raw + struct.pack("<I", zlib.crc32(raw))
    return bank(81)+bank(82)


def make_fixture(case):
    scene = case["stage"]
    need(STAGE.fullmatch(scene), "Bad stage")
    w, s = map(int, scene.split("-"))
    form, native = case.get("form",0), case.get("native",0)
    allow = bool(case.get("picker",False))
    kind = case["fixture"]
    if kind == "journey":
        need(case.get("prior") and not (form or native or allow or "spawn" in case),
             "Journeys must continue from the previous course")
        return new_file()
    if kind == "new":
        need(scene == "01-01" and not (form or native or allow), "Invalid new game")
        return new_file()
    if kind == "legacy":
        return legacy(w,s,form,native,case.get("red",0),allow)
    need(kind == "route", "Unknown starting save")
    return fixture(w,s,allow,form,native)


def inspect_save(data, course, *, inventory=False):
    w,s = map(int, course.split("-"))
    need(len(data) in (3184,10960), "Unknown journal length")
    size = len(data)//2
    banks = []
    offsets = [0, size]
    if size == 5480 and struct.unpack_from("<II", data) == (0x57425232, 1):
        # First commit after a v1 migration writes only v2 bank 1. The
        # original two short banks at 0 and 1592 remain intact until
        # the next commit. Validate them separately without guessing.
        legacy_state = inspect_save(data[:3184], course)
        need(not any(data[3184:size]), "Unexpected migration padding")
        need(struct.unpack_from("<I",data,size+8)[0] > legacy_state['sequence'],
             "Migration bank was not advanced")
        offsets = [size]
    for n in offsets:
        bank = data[n:n+size]
        magic,version,seq,flags = struct.unpack_from("<4I",bank)
        need(magic == 0x57425232 and (version,size) in ((1,1592),(2,5480)),
             "Wrong journal header")
        need(zlib.crc32(bank[:-4]) == struct.unpack_from("<I",bank,size-4)[0],
             "Bad journal CRC")
        mask = bank[20+(w-1)*48+s]
        score,lives,coins = struct.unpack_from("<IHB",bank,468)
        banks.append(dict(sequence=seq, revision=version, mask=mask,
                          stars=sum(bool(mask & k) for k in (4,8,16)), score=score,
                          lives=lives, coins=coins, picker=not bool(flags & 2)))
        if inventory:
            banks[-1].update(zip(("costume","item","ordinary","extra"),bank[464:468]))
    return max(banks,key=lambda b:b['sequence'])


def entry_inventory(journal, case):
    """Confirm the earned equipment for an input trace without touching either bank."""
    state=inspect_save(journal, case["stage"],inventory=True)
    actual={key:state[key] for key in ("costume","item","ordinary","extra")}
    expected=case.get("enter_with",{})
    need(isinstance(expected,dict) and expected.keys()<=actual.keys(),
         "Invalid entry inventory check")
    for key,value in expected.items():
        need(actual[key]==value,
             f"Wrong {key} entering {case['id']}. Expected {value}, saved {actual[key]}")
    return actual


def unpack_state(path):
    # Local Azahar libretro state. The first 256 bytes contain metadata.
    return subprocess.check_output(["zstd","-qdc"],input=path.read_bytes()[256:])


def position(raw):
    # Read-only probes in the USA Gold executable. Require valid pointers
    # and known neighbouring data before interpreting the actor as a player.
    words = lambda *a: struct.pack("<"+"I"*len(a), *a)
    loc = raw.find(words(0x5d198c,0x4eb888))
    need(loc >= 0, "Incompatible data layout")
    static = loc - 0x61e0f4
    def ptr(offset):
        need(0 <= offset <= len(raw)-4, "Pointer outside snapshot")
        return struct.unpack_from("<I",raw,offset)[0]
    base = ptr(static+0x5e74b8)
    need(0x14000000 <= base < 0x20000000, "Incompatible heap")
    anchor = raw.find(words(0x5d1b20,base+0x1c,32))
    need(anchor >= 0, "Missing heap anchor")
    heap = anchor - base - 0x10
    node = ptr(static+0x5eb530)
    need(node >= 0x14000000, "No live player")
    player = ptr(heap+node+0x40)
    need(player >= 0x14000000 and 0 <= heap+player < len(raw)-0x11f2, "Wrong player")
    x,y,z = struct.unpack_from("<fff",raw,heap+player+0x34)
    need(all(math.isfinite(v) and abs(v)<100000 for v in (x,y,z)), "Invalid coordinates")
    return dict(x=x, y=y, z=z, power=raw[heap+player+0x11f1])


def clear_receipt(raw, stage, exit_bit):
    events = []
    for m in re.finditer(b"LOGW", raw):
        if len(raw)-m.start()<48:
            continue
        _,seq,tag,*args = struct.unpack_from("<II24sIIII",raw,m.start())
        if 0 < seq < 1000000:
            events.append((seq, tag.split(b"\0",1)[0], *args))
    events.sort()
    world,course = map(int,stage.split("-"))
    reached = [r for r in events if r[1] == b"clear" and r[2]==world*256+course and r[4] & exit_bit]
    need(reached, "Did not record the requested exit")
    last = reached[-1]
    need(any(r[0] > last[0] and r[1:4]==(b"SD commit",0,5480) for r in events), "Missing save receipt")
    need(any(r[0] > last[0] and r[1]==b"map pages" and r[3]==1 for r in events), "No return to the map")
    return last[4]


def copy_tree(src, dest):
    need(not dest.exists() and src.is_dir(), "Expected a fresh private test directory")
    need(not any(f.is_symlink() for f in src.rglob("*")), "Symlink in test template")
    if sys.platform == "darwin" and src.stat().st_dev == dest.parent.stat().st_dev:
        subprocess.run(["cp","-cR",str(src),str(dest)],check=True)
    else:
        shutil.copytree(src,dest)


def stage_profile(p, base, build, case):
    root=p/"azahar"
    mods=root/"load"/"mods"
    mods.mkdir(parents=True)
    for sub in ("sdmc","nand","sysdata","shaders"):
        if (base/sub).is_dir():
            copy_tree(base/sub,root/sub)
    (root/"sdmc").mkdir(exist_ok=True)
    blob=make_fixture(case)
    (root/"sdmc"/SAVE).write_bytes(blob)
    copy_tree(build,mods/TITLE)
    (mods/TITLE/"build.json").unlink()
    if "spawn" in case:
        sys.path.insert(0,str(HERE.parent/"course"))
        import gold
        stage=mods/TITLE/"romfs"/"Course"/("W"+case["stage"]+".sarc")
        arc=gold.load_gold(stage)
        sections=gold.blocks(arc["course/course1.bin"])
        ent=bytearray(sections[6])
        need(len(ent)>=12 and ent[8]==0,"Cannot move entrance 0")
        struct.pack_into("<HH",ent,0,*case["spawn"])
        if "zone" in case:
            ent[13]=case["zone"]
        sections[6]=ent
        arc["course/course1.bin"]=gold.rebuild(sections)
        stage.write_bytes(gold.sarc(arc))
    return blob


class Host:
    def __init__(self, runner, game, profile, stream, seconds, sampled=False):
        cmd = [str(runner), str(profile), str(game)]
        if sampled:
            cmd.append("--sampled")
        self.process = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                        stderr=stream, text=True, bufsize=1)
        self.timer = Timer(seconds, self.process.kill)
        self.timer.daemon = True
        self.timer.start()

    def command(self, words):
        p=self.process
        p.stdin.write(words+"\n")
        p.stdin.flush()
        rows=[]
        for line in p.stdout:
            rows.append(line.rstrip())
            if line.startswith("READY "):
                return rows
        raise RuntimeError("Host exited before completing controls: " + str(rows[-3:]))

    def close(self):
        try:
            if self.process.poll() is None:
                try:
                    self.process.communicate("quit\n", timeout=12)
                except subprocess.TimeoutExpired:
                    self.process.kill()
                    self.process.communicate()
            need(self.process.returncode==0,"Runner shutdown failed")
        finally:
            self.timer.cancel()


def checkpoint(host, directory, name):
    path=directory/(name+".sav")
    host.command("save "+name)
    try:
        return position(unpack_state(path))
    finally:
        path.unlink(missing_ok=True)


def compare_frame(ppm, original):
    """Whole 400x240 upper display, excluding only the lower screen."""
    header=b"P6\n400 480\n255\n"
    need(ppm.startswith(header) and len(ppm)==len(header)+576000,"Missing or invalid capture")
    frame=ppm[len(header):len(header)+288000]
    metric=dict(top_sha256=sha(frame),bottom_sha256=sha(ppm[-288000:]))
    if original and original.is_file():
        old=original.read_bytes()
        need(old.startswith(header) and len(old)==len(ppm),"Wrong baseline screen layout")
        old=old[len(header):len(header)+288000]
        metric["changed_pixels"]=0 if old==frame else sum(
            frame[i:i+3]!=old[i:i+3] for i in range(0, len(frame), 3))
    return metric


def play(host, temp, directory, case, a):
    moves, snap, total=inputs((HERE/"routes"/case["file"]).read_text())
    named={int(k):v for k,v in case.get("shots",{}).items()}
    snap.update(named)
    snap.setdefault(total, "end")
    target=min(total, a.until or total)
    anchors={int(k):v for k,v in case.get("anchors",{}).items()}
    snap={f:n for f,n in snap.items() if 0<f<=target}
    snap.setdefault(target,"endpoint")
    markers=sorted(x for x in set(snap)|set(anchors) if x <= target)
    checks, rendered, run, recorded = [], [], [], []
    start=advanced=0
    for stop in markers:
        part=segment(moves,start,stop)
        run.append(part)
        recorded.append(part)
        if stop in anchors:
            # Only a neutral wait is permitted: do not teleport or patch
            # player state to make an input sequence pass. Refuse unknown poses.
            host.command(" ".join(run))
            run.clear()
            pos=checkpoint(host,temp,"measure")
            anchor=anchors[stop]
            option=next((v for v in anchor["options"]
                         if abs(v["x"]-pos["x"])<=.001 and abs(v["y"]-pos["y"])<=.001),None)
            need(option is not None, f"Unrecognized pose at frame {stop}: {pos}")
            wait=option["wait"]
            need(isinstance(wait,int) and 0<=wait<=5, "Invalid neutral delay")
            checks.append(dict(at=stop,position=pos,neutral=wait))
            if wait:
                run.append(str(wait))
                recorded.append(str(wait))
                advanced+=wait
        if stop in snap:
            tag=f"frame{stop:06}"
            run.append(f"pic {tag}")
            rendered.append(dict(frame=stop,actual=stop+advanced,tag=tag,label=snap[stop]))
        start=stop
    branch_records=[]
    if a.branch:
        need(not case.get("exit") or target<total, "Choose a point before the stage exit")
        run.append("remember start")
        host.command(" ".join(run))
        run.clear()
        for j,path in enumerate(a.branch):
            inp,_,count=inputs(path.read_text())
            part=segment(inp,0,count)
            tag=f"branch{j:03}"
            now=time.monotonic()
            host.command("recall start "+part+" pic "+tag)
            branch_records.append(dict(controls=part,from_frame=target+advanced,frames=count,
                                       seconds=round(time.monotonic()-now,3),tag=tag))
            rendered.append(dict(frame=target+count,actual=target+advanced+count,tag=tag,label=path.stem))
    need_receipt = bool(case.get("exit") and not a.branch and target==total)
    if need_receipt:
        run.append("save finish")
    if run:
        host.command(" ".join(run))
    (directory/"replayed.txt").write_text(" ".join(recorded)+"\n")
    for frame in rendered:
        fn=frame["tag"]+".ppm"
        baseline=a.baseline/case["id"]/fn if a.baseline else None
        frame.update(compare_frame((temp/fn).read_bytes(),baseline))
        shutil.move(str(temp/fn),str(directory/fn))
    info=dict(frames=target+advanced,branches=branch_records,anchors=checks,captures=rendered)
    if need_receipt:
        path=temp/"finish.sav"
        mask=clear_receipt(unpack_state(path),case["stage"],case["exit"])
        info["clear_mask"]=mask
        if a.keep:
            info["state_sha256"]=filehash(path)
            shutil.move(str(path),str(directory/"finish.sav"))
    return info


def approach(case, catalog):
    chain=[]
    while case.get("prior"):
        need(case["fixture"]=="journey" and not "spawn" in case,"Invalid route dependency")
        need(case["prior"] in catalog and case["prior"] not in chain,"Invalid course order")
        chain.append(case["prior"])
        case=catalog[chain[-1]]
        need(case.get("exit") and "spawn" not in case,"Route depends on a diagnostic")
    if chain:
        need(case["fixture"]=="new","A journey must start on an empty file")
    return [catalog[name] for name in reversed(chain)]


OPEN_EXISTING = "512 5D 11 6A 132 8A 350"


def resume_clear(folder, chain, game):
    """Load an unmodified two-bank map save and bind it to its preceding result."""
    need(chain, "A saved map can only precede a journey")
    prior=chain[-1]
    receipt=json.loads((folder/"receipt.json").read_text())
    need(receipt["status"]=="route cleared" and not receipt["relocated"] and
         receipt["fixture"]==prior["fixture"] and not receipt["sample_only"],
         "Expected a complete, non-relocated clear")
    need(receipt["game_sha256"]==game and receipt["id"]==prior["id"] and
         receipt["stage"]==prior["stage"],"Wrong game or predecessor")
    journal=(folder/"journal.bin").read_bytes()
    need(sha(journal)==receipt["journal_sha256"],"Predecessor save changed")
    state=inspect_save(journal,prior["stage"])
    need(state==receipt["journal"] and state["mask"]==receipt["clear_mask"] and
         state["mask"]&prior["exit"],"Prior exit was not saved")
    for key,value in prior.get("expected",{}).items():
        need(state[key]==value,"Unexpected prior value for "+key)
    return journal,dict(id=prior["id"],build=receipt["build"],journal=sha(journal),
                        startup=OPEN_EXISTING)


def play_previous(host,temp,folder,chain,args,buildid):
    from copy import copy
    opts=copy(args)
    opts.branch=opts.baseline=opts.until=None
    opts.keep=False
    for entry in chain:
        # Use the original controls, including position checks. No respawn or
        # editing the number of coins, lives, stored item, suit or map cursor.
        out=folder/entry["id"]
        out.mkdir()
        inventory=entry_inventory((temp/"azahar"/"sdmc"/SAVE).read_bytes(),entry)
        result=play(host,temp,out,{**entry,"shots":{}},opts)
        state=inspect_save((temp/"azahar"/"sdmc"/SAVE).read_bytes(),entry["stage"])
        need(state["mask"]==result["clear_mask"],"Prior clear was not saved")
        for k,v in entry.get("expected",{}).items():
            need(state[k]==v,"Unexpected prior value for "+k)
        (out/"journal.json").write_text(json.dumps(state,indent=2)+"\n")
        if args.keep and not args.sampled:
            journal=(temp/"azahar"/"sdmc"/SAVE).read_bytes()
            (out/"journal.bin").write_bytes(journal)
            proof=dict(id=entry["id"],stage=entry["stage"],fixture=entry["fixture"],
                       relocated=False,sample_only=False,build=buildid,entry=inventory,
                       game_sha256=args.game_sha256,status="route cleared",
                       journal=state,journal_sha256=sha(journal),clear_mask=result["clear_mask"])
            (out/"receipt.json").write_text(json.dumps(proof,indent=2)+"\n")
    return (temp/"azahar"/"sdmc"/SAVE).read_bytes()


def execute(case,a,buildid):
    result=dict(id=case["id"],stage=case["stage"],fixture=case["fixture"],
                relocated="spawn" in case,build=buildid,
                host_sha256=filehash(a.host),game_sha256=a.game_sha256, sample_only=a.sampled, status="error")
    name=case["id"]
    need(SAFE.fullmatch(name) and re.fullmatch(r"[A-Za-z0-9_-]+\.txt",case["file"]),
         "Invalid test name")
    directory=a.out/name
    directory.mkdir()
    now=time.monotonic()
    try:
        with tempfile.TemporaryDirectory(prefix="replay-",dir=a.out) as folder:
            temp=Path(folder)
            before=stage_profile(temp,a.template,a.build,case)
            chain=approach(case,a.catalog)
            if a.from_clear:
                before,result["resumed"]=resume_clear(a.from_clear,chain,a.game_sha256)
                result["entry"]=entry_inventory(before,case)
                (temp/"azahar"/"sdmc"/SAVE).write_bytes(before)
                chain=[]
            result["previous"]=[entry["id"] for entry in chain]
            with (directory/"host.log").open("wb") as log:
                host=Host(a.host,a.game,temp,log,a.timeout,a.sampled)
                try:
                    if a.from_clear:
                        host.command(OPEN_EXISTING)
                    if chain:
                        before=play_previous(host,temp,directory,chain,a,buildid)
                    if not a.from_clear:
                        result["entry"]=entry_inventory(before,case)
                    result["initial_save"]=sha(before)
                    result.update(play(host,temp,directory,case,a))
                except Exception as cause:
                    for capture in temp.glob("frame*.ppm"):
                        shutil.move(str(capture),str(directory/capture.name))
                    if (temp/"trace.log").is_file():
                        shutil.move(str(temp/"trace.log"),str(directory/"trace.log"))
                    try:
                        host.close()
                    except Exception:
                        pass
                    raise cause
                else:
                    host.close()
            after=(temp/"azahar"/"sdmc"/SAVE).read_bytes()
            result["journal"]=state=inspect_save(after,case["stage"])
            result["journal_sha256"]=sha(after)
            if a.keep:
                (directory/"journal.bin").write_bytes(after)
            if "clear_mask" in result:
                need(state["mask"]==result["clear_mask"],"Trace and journal differ")
                need(state["sequence"]>inspect_save(before,case["stage"])["sequence"],
                     "Journal did not advance")
                for key,val in case.get("expected",{}).items():
                    need(state[key]==val, f"Expected {key}={val}, found {state[key]}")
                result["status"]="diagnostic exit" if "spawn" in case else "route cleared"
            else:
                result["status"]="captured"
    except Exception as e:
        result["error"]=str(e)
    result["seconds"]=round(time.monotonic()-now,3)
    (directory/"receipt.json").write_text(json.dumps(result,indent=2)+"\n")
    return result


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for k in ("game","build","host","template","out"):
        p.add_argument("--"+k, type=Path, required=True)
    p.add_argument("--case",action="append",default=[])
    p.add_argument("--from-clear",type=Path,
                   help="Start at an earned map save in a previous case folder. Records the restart and prior build.")
    p.add_argument("--scope",type=Path, help="Select scripts for all affected courses in scope.py output")
    p.add_argument("--until",type=int,help="Stop after a frame in the input script")
    p.add_argument("--branch",type=Path,action="append",help="Test a continuation from --until in memory")
    p.add_argument("--sampled",action="store_true",help="Skip readback between captures on compatible hosts")
    p.add_argument("--keep",action="store_true",help="Keep local proof states, which contain private material")
    p.add_argument("--jobs",type=int,choices=range(1,5),default=1)
    p.add_argument("--timeout",type=int,default=300)
    p.add_argument("--baseline",type=Path,help="Compare each top-screen capture to a previous run")
    a=p.parse_args()
    need(a.game.is_file() and a.host.is_file() and a.template.is_dir(),"Missing required test input")
    need(a.timeout>0 and (a.until is None or a.until>0),"Invalid time or frame limit")
    need(not a.from_clear or (len(a.case)==1 and not a.scope),"Resuming needs one exact destination case")
    need(not a.branch or (a.until and len(a.case)==1),"Forks require --until and exactly one --case")
    for key in ("game","host","template","build","out"):
        setattr(a,key,getattr(a,key).resolve())
    for parent in (a.build,a.template):
        need(not a.out.is_relative_to(parent),"Use output outside the input directories")
    cases=json.loads((HERE/"cases.json").read_text())
    need(len({case["id"] for case in cases})==len(cases),"Duplicate case ID")
    need(set(a.case)<={case["id"] for case in cases},"Unknown case")
    a.catalog={c["id"]:c for c in cases}
    a.game_sha256=filehash(a.game)
    if a.case:
        cases=[c for c in cases if c["id"] in a.case]
    report={}
    if a.scope:
        src=json.loads(a.scope.read_text())
        wanted=src["affected"]
        cases=[c for c in cases if c["stage"] in wanted]
        report["affected"]=sorted(wanted)
        report["no_script"]=sorted(set(wanted)-{c["stage"] for c in cases})
        print("Affected courses without scripts",len(report["no_script"]))
    need(cases,"No matching scripts. Add a route for the requested stage.")
    buildid=verify_build(a.build)
    a.out.mkdir(parents=True)
    rows=[]
    started=time.monotonic()
    with ThreadPoolExecutor(max_workers=a.jobs) as pool:
        jobs=[pool.submit(execute,c,a,buildid) for c in cases]
        for job in as_completed(jobs):
            r=job.result()
            print(r["id"],r["status"],r["seconds"],r.get("error",""),flush=True)
            rows.append(r)
    report.update(seconds=round(time.monotonic()-started,3),build=buildid,
                  cases=sorted(rows,key=lambda r:r["id"]))
    (a.out/"report.json").write_text(json.dumps(report,indent=2)+"\n")
    return int(any(r["status"]=="error" for r in rows))


if __name__=="__main__":
    sys.exit(main())
