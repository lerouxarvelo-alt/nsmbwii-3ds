#!/usr/bin/env python3
"""Compose Gold USA modules. Run list and plan without a game or toolchain."""
import argparse, json, os, subprocess, sys
from pathlib import Path
sys.dont_write_bytecode=True
from framework.graph import Catalog,conflicts,read,ROOT

def tokens(items):
    return [v.strip() for s in items for v in s.split(',') if v.strip()]
def selection(p):
    preset=p.add_mutually_exclusive_group()
    preset.add_argument('--preset',help='Name shown by list. The default is world-one.')
    preset.add_argument('--only',action='append',default=[],metavar='ID,...',help='Select just these features plus their dependencies.')
    p.add_argument('--add',action='append',default=[],metavar='ID,...')
    p.add_argument('--without',action='append',default=[],metavar='ID,...')
    p.add_argument('--addon',action='append',default=[],type=Path,help='Local module folder with module.json.')
def parser():
    a=argparse.ArgumentParser(description=__doc__)
    sub=a.add_subparsers(dest='cmd',required=True)
    sub.add_parser('list',help='Show modules and preset recipes.')
    p=sub.add_parser('plan',help='Explain a selection and check for conflicting patches.')
    selection(p)
    p.add_argument('--json',action='store_true',help='Print a portable integration manifest.')
    p.add_argument('--against',type=Path,help='Compare with another manifest and return 2 if patches overlap.')
    p=sub.add_parser('build',help='Write a new, private LayeredFS directory.')
    selection(p)
    p.add_argument('--out',type=Path,required=True,help='New output directory. Must not already exist.')
    p.add_argument('--work',type=Path,help='New working folder to keep intermediates outside the repository.')
    p.add_argument('--prepared',type=Path,help='Reuse generated course and animation data from an earlier --work directory.')
    p.add_argument('--gold',type=Path,help='Directory containing code.bin and exheader.bin.')
    p.add_argument('--romfs',type=Path,help='USA Gold RomFS directory.')
    p.add_argument('--wii',type=Path,help='Extracted root with Stage, WorldMap, Object, Sound, Env and other feature inputs such as Effect, MovieDemo and US/Layout.')
    p.add_argument('--base',type=Path,help='Private power-up input prepared by tools/wii_inputs.py in powerups/.')
    p.add_argument('--headers',type=Path,help='Pinned nsmb2-headers checkout.')
    p.add_argument('--debug',action='store_true',help='Include a bounded in-memory trace of game events.')
    p.add_argument('--slot',metavar='WW-SS',help='Courses preset only. Use one conversion as the stock 1-1 slot.')
    p=sub.add_parser('verify',help='Check file hashes and branch destinations in a local build.')
    p.add_argument('path',type=Path)
    return a
def main(argv=None):
    a=parser().parse_args(argv)
    if a.cmd=='verify':
        from framework.compiler import verify
        verify(a.path)
        print('All files and hooks verified.')
        return 0
    catalog=Catalog(getattr(a,'addon',()))
    if a.cmd=='list':
        for kind,entries in [('Presets',catalog.presets),('Modules',catalog.features)]:
            print(kind)
            for n,info in entries.items():
                deps=info.get('requires',[])
                print(f'  {n:17} {info["description"]}'+(' Needs '+', '.join(deps)+'.' if deps else ''))
        return 0
    plan=catalog.plan(a.preset,tokens(a.only),tokens(a.add),tokens(a.without))
    if a.cmd=='plan':
        report=plan.report()
        issues=[]
        if a.against:
            other=read(a.against)
            issues=conflicts(report,other)
            report['overlaps']=issues
        if a.json:print(json.dumps(report,indent=2))
        else:
            print('Enabled  '+' + '.join(plan.selected))
            print('Inputs   '+', '.join(plan.inputs))
            print(f'{len(plan.hooks)} code locations and {len(plan.files)} file patterns')
            for section in (plan.hooks,plan.files):
                for k,v in section.items():print(f'  {k:36} {v}')
            if issues:print('Overlapping patches\n  '+'\n  '.join(issues))
        return 2 if issues else 0
    from framework.build import build
    build(a,plan,catalog)
    return 0
if __name__=='__main__':
    try:raise SystemExit(main())
    except (ValueError,KeyError,RuntimeError,OSError,subprocess.CalledProcessError) as e:
        print(f'Could not complete this command. {e}',file=sys.stderr)
        raise SystemExit(1)
