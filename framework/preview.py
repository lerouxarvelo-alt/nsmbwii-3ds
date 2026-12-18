"""Course files selected by the World 1 runtime, including its event variants."""
import re


MAIN=(1,2,3,4,5,6,20,22,24,26,27,28,29,33,34,35,36,40,41)
REQUESTS=(1,2,3,5,6)


def course_names(friends):
    names={f'W01-{n:02d}.sarc' for n in MAIN}
    # Campaign::courseName changes W to F while an active request is present.
    # The red-switch H variant has no source in this region.
    if friends:
        names.update(f'F01-{n:02d}.sarc' for n in REQUESTS)
    return names


def check_stops(source):
    stops=[int(k,16) for k in re.findall(r'\{0x01([0-9a-fA-F]{2}),',source.read_text())]
    if sorted(stops)!=list(REQUESTS):
        raise ValueError(f'Unexpected World 1 Toad requests in {source.name}: {stops}')


def require_courses(actual,friends,exact=True):
    expected=course_names(friends)
    missing=expected-set(actual)
    if missing:
        raise ValueError('Missing World 1 course files: '+', '.join(sorted(missing)))
    extra=set(actual)-expected
    if exact and extra:
        raise ValueError('Unexpected World 1 course files: '+', '.join(sorted(extra)))
    return expected



# Only the first map and its course assets are reachable in this preset.
# Leave shared course jingles, first-world map music, alternate takes and
# both speeds of the boss, adventure, athletic, cave and water cues intact.
def later_world_asset(path):
    if re.fullmatch(r'Layout/Wii(?:World|Luigi)0[2-9]\.arc',path):
        return True
    if re.fullmatch(r'Demo/(?:Actor/W|Map/W|Tide/R)[2-9]\.bin',path):
        return True
    cue=re.fullmatch(r'Sound/Twin/([CS])([A-F0-9]{2})\.bcstm',path)
    if cue:
        number=int(cue[2],16)
        return (cue[1]=='S' or 0x09<=number<=0x16 or 0x23<=number<=0x28 or
                0x33<=number<=0x3a or 0x4c<=number<=0x4f)
    return False


def trim_assets(rom):
    """Use staged courses as the authority for tile sets, including rescues."""
    files=list(rom.rglob('*'))
    courses=b''.join(f.read_bytes() for f in (rom/'Course').glob('*.sarc'))
    tiles={t.decode('ascii') for t in re.findall(rb'(?:M|S[12])_WC\d+',courses)}
    for key in tiles:
        if not (rom/'Unit'/(key+'.sarc')).is_file():
            raise ValueError('Missing tile set '+key)
    for file in files:
        if not file.is_file():continue
        name=file.relative_to(rom).as_posix()
        if later_world_asset(name):
            file.unlink()
        elif tiles and re.fullmatch(r'Unit/(?:M|S[12])_WC\d+\.sarc',name):
            if file.stem not in tiles:file.unlink()
