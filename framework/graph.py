"""Plan a build using only JSON and the standard library. Never import add-ons."""
import json,re
from dataclasses import dataclass
from pathlib import Path
from fnmatch import fnmatchcase

ROOT=Path(__file__).resolve().parents[1]
NAME=re.compile(r'[a-z][a-z0-9]*(?:-[a-z0-9]+)*\Z')
SYMBOL=re.compile(r'[A-Za-z_]\w*(?:::[A-Za-z_]\w*)*\Z')
TITLE='0004000000137E00'

def read(path):
    try: return json.loads(path.read_text(encoding='utf-8'))
    except (OSError,ValueError) as e: raise ValueError(f'{path.name} could not be read. {e}') from e

def safe(path):
    parts=path.split('/')
    if not path or '\\' in path or ':' in path or any(p in ('','.','..') for p in parts):
        raise ValueError(f'Unsafe relative path {path!r}')
    return path

def address(s):
    x=int(str(s),0)
    if not 0x100000<=x<0x56a400 or x%4:raise ValueError(f'Expected a Gold ARM address. Found {s}')
    return f'0x{x:08x}'

def clash(a,b):
    a,b=a.casefold(),b.casefold()
    return fnmatchcase(a,b) or fnmatchcase(b,a)

def conflicts(left,right):
    shared=sorted(set(left['hooks']) & set(right['hooks']))
    files=sorted({(a,b) for a in left['files'] for b in right['files'] if clash(a,b)})
    return [f'{h}   {left["hooks"][h]} / {right["hooks"][h]}' for h in shared]+[
        f'romfs/{a}   {left["files"][a]} / {right["files"][b]}' for a,b in files]

@dataclass
class Plan:
    choices: list
    selected: list
    inputs: list
    hooks: dict
    files: dict
    addons: dict
    def __contains__(self,name):return name in self.selected
    def report(self):
        return {'format':1,'title':TITLE,'requested':self.choices,'enabled':self.selected,
                'inputs':self.inputs,'hooks':self.hooks,'files':self.files}
    def macros(self,features):
        return ''.join('#define TWIN_'+n.upper().replace('-','_')+' '+str(int(n in self))+'\n' for n in sorted(features))

class Catalog:
    def __init__(self,addons=()):
        self.features={}
        self.presets={p.stem:read(p) for p in sorted((ROOT/'presets').glob('*.json'))}
        self.addons={}
        for file in sorted((ROOT/'modules').glob('*/module.json')):
            info=read(file)
            if info['id']!=file.parent.name:raise ValueError(f'Bad module name in {file.parent}')
            self.register(info)
        for folder in addons:
            folder=Path(folder).expanduser().resolve()
            info=read(folder/'module.json')
            self.register(info)
            n=info['id']
            if 'header' in info:
                header=safe(info['header'])
                if not re.fullmatch(r'[a-zA-Z_]\w*\.hpp',header) or not (folder/header).is_file():
                    raise ValueError(f'{n} needs its own .hpp entry file')
                if 'engine' not in info['requires']:
                    raise ValueError(f'{n} must declare engine to use C++')
            if info.get('callbacks') and not info.get('header'):raise ValueError(f'{n} needs a header for callbacks')
            for k,v in info.get('callbacks',{}).items():
                if k not in ('tick','clear') or not SYMBOL.fullmatch(v):
                    raise ValueError(f'{n} has an invalid callback {k} = {v}')
            for file in info['files']:
                if not (folder/'romfs'/file).is_file():raise ValueError(f'{n} needs romfs/{file}')
            self.addons[n]=folder
    def register(self,info):
        n=info['id']
        if not NAME.fullmatch(n) or n in self.features:raise ValueError(f'Duplicate or invalid module {n}')
        for key in ('inputs','requires','hooks','files','conflicts'):
            values=info.setdefault(key,[])
            if not isinstance(values,list) or not all(isinstance(v,str) for v in values):
                raise ValueError(f'{n} needs a list of strings for {key}')
        info['hooks']=[address(x) for x in info['hooks']]
        for path in info['files']:safe(path)
        self.features[n]=info
    def plan(self,preset=None,only=(),add=(),without=()):
        if only and preset:raise ValueError('Choose either --only or --preset')
        if not only and not preset and not self.addons:preset='world-one'
        excluded=set(without)
        if preset and preset not in self.presets:raise ValueError('Unknown preset '+preset)
        seeds=list(only) if only else list(self.presets[preset]['features']) if preset else []
        choices=list(dict.fromkeys([n for n in seeds if n not in excluded]+list(add)+list(self.addons)))
        for n in set(seeds)|set(add)|excluded:
            if n not in self.features:raise ValueError('Unknown feature '+n)
        if not choices:raise ValueError('No features selected')
        ordered=[]
        def visit(n,prev):
            if n not in self.features:raise ValueError(f'Unknown dependency {n}')
            if n in excluded:raise ValueError('Required feature was disabled. '+' -> '.join(prev+[n]))
            if n in prev:raise ValueError('Dependency cycle. '+' -> '.join(prev+[n]))
            if n in ordered:return
            for dep in self.features[n]['requires']:visit(dep,prev+[n])
            ordered.append(n)
        for n in choices:visit(n,[])
        powers=set(ordered)&{'ice','penguin','propeller'}
        if powers and not set(ordered)&{'picker','blocks','starting-items'}:
            if 'starting-items' in excluded:raise ValueError('Add picker or blocks so a player can obtain the selected suits')
            visit('starting-items',[])
        if 'starting-items' in ordered and not powers:raise ValueError('Choose ice, penguin or propeller for starting-items')
        hooks,files={},{}
        def reserve(name,addresses,assets):
            for a in addresses:
                if a in hooks:raise ValueError(f'{name} and {hooks[a]} both replace {a}')
                hooks[a]=name
            for file in assets:
                for f,owner in files.items():
                    if clash(f,file):raise ValueError(f'{name} and {owner} both change romfs/{file}')
                files[file]=name
        for n in ordered:
            info=self.features[n]
            for other in info['conflicts']:
                if other in ordered:raise ValueError(f'{other} conflicts with {n}')
            reserve(n,info['hooks'],info['files'])
        # Both houses use the same generated sheet when enabled together.
        if 'panels' in ordered or 'blast' in ordered:
            reserve('panels' if 'panels' in ordered else 'blast',[],['Demo/Sheets/Houses.bin'])
        # Both runtimes provide the same callback interface. The full suit
        # adapter already owns these bindings, so each site is patched once.
        if 'suits' not in ordered:
            if {'panels','blast'} & set(ordered):reserve('engine',['0x0042b368'],[])
            if 'blast' in ordered:
                reserve('blast',['0x002e3ae4','0x001c55e8'],[])
                if 'spin' not in ordered:reserve('blast',['0x001ff354'],[])
            if 'spin' in ordered:reserve('spin',['0x001ff354','0x00243e08'],[])
            if 'map' in ordered or 'picker' in ordered:reserve('engine',['0x0047d550'],[])
        inputs=sorted({v for n in ordered for v in self.features[n]['inputs']})
        return Plan(choices,ordered,inputs,dict(sorted(hooks.items())),dict(sorted(files.items())),self.addons)
