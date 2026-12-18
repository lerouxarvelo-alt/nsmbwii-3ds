"""Recover native Wii world positions and per-link walk and jump paths."""
from pathlib import Path
from collections import defaultdict,deque
import json,csv,math,os,sys
S=Path(__file__).resolve().parent
W=Path(os.environ.get('NSMB_DUAL_OUT',S.parent))
sys.path.insert(0,str(S.parent/'course'))
from wii import load_wii
from functools import lru_cache
@lru_cache(maxsize=1)
def table():
    folder=Path(os.environ.get('NSMBW_WORLD_MAP',S.parent/'private/WorldMap'))
    return load_wii(folder/'RouteInfo.arc')
def pathlines(w,typ):
 for key,raw in sorted(table().items()):
    if not key.startswith(f'W{w}/{typ}') or not key.endswith('.csv'):continue
    for r in csv.reader(raw.decode('cp932',errors='strict').splitlines()):
        if r and r[0]:yield r,Path(key).stem.endswith('b')
class Land:
 def __init__(self,w):
    self.w=w
    self.background=json.loads((W/f'scenery/out/W{w}.json').read_text())
    self.points=self.background['points'];self.nodes={};self.edges=defaultdict(dict)
    self.jumps=set();self.oneside=set();self.kind={}
    for r,b in pathlines(w,'point'):
        self.nodes[r[1]]=r
    self.special=[k for k in self.nodes if k.startswith('W')]
    for r,b in pathlines(w,'route'):
        if len(r[0])!=9:continue
        n=r[0][1:5];d=r[0][5:]
        if b:
            n='b_'+n if 'b_'+n in self.points else n
            d='b_'+d if 'b_'+d in self.points else d
        self.edges[n][d]=self.edges[d][n]=r[1]
        if 'ジャンプ' in r[1]:
            self.jumps.add((n,d));self.jumps.add((d,n))
 def links(self,a,through=False):
    todo=deque([[a]])
    seen={a}
    while todo:
        t=todo.popleft()
        for b in self.edges[t[-1]]:
            if b in seen:continue
            seen.add(b)
            route=t+[b]
            if b in self.special or b=="Fs00":yield route
            if through or b not in self.special:todo.append(route)
 def shortest(self,a,b):
    for cross in (False,True):
        for t in self.links(a,cross):
            if t[-1]==b:return t
    return []
if __name__=='__main__':
 for w in range(1,10):
    x=Land(w)
    print(w,' '.join(k[2:]+':'+','.join(t[-1][2:] for t in x.links(k) if t[-1]>k)for k in x.special if any(t[-1]>k for t in x.links(k))))
    print('other',[(k,r[2])for k,r in x.nodes.items() if not k.startswith('W') and r[2] and ('stop'not in r[2])][:9], 'missing',list(set(x.edges)-set(x.points))[:6])


# Encode Wii's clear and alternate-clear gates. Letters keep the map order in
# sync with the point tables even where the tower/castle has a high file ID.
ID={'T':22,'C':24,'G':21,'A':38,'W':36,'!':30, 'H':0,'D':20,'X':46}
ID.update({str(i):i for i in range(1,9)})
ID.update({'a':26,'b':27,'c':28,'d':29})
suffix={i:f'{i:02}' for i in range(1,9)}
suffix.update({22:'T0',24:'C0',21:'G0',38:'A0',36:'W0',26:'K0',27:'K1',28:'K2',29:'K3',46:'X0'})
rules=[
 'H1 12 23b 3Tc 3!W T4 456d 5C 6C',
 'H12 13a 23a 3T T4b 456 4!C 5Cc 6Cc 6!W',
 'H1 12 23GT 3a GbT G!W T4 4C 4!5c 5!d 5*',
 'H1 123a 2T 3T T4 T!W 4Gb G5 G!Cd 5Cc CA',
 'H1 123a 2T 3T T4 45Gb 5Cc GCc G!W',
 'H1 123 24 3T 4Ta T5b 56 5!C 6Cc 6!W CA',
 'H1 12a 23 3Tb TG T!6 G4d G!5 45 5C 6Cc',
 'H1 12 23 2!7 3T T4 45 56 6A 7A AC',
 'H12345678']
ID['*']=30
def graph(num):
 q=Land(num)
 if num in (2,6):q.edges['Fd00']['Fd01']=q.edges['Fd01']['Fd00']='warp'
 if num==3:q.edges['Fl00']['Fl01']=q.edges['Fl01']['Fl00']='warp'
 def node(s):
    if s==0:return next(k for k in q.points if k.startswith(f'W{num}S'))
    if s==30:return 'Fs00'
    return f'W{num}'+suffix[s]
 edges=[]
 sequence_rules=rules[num-1].split()
 theater=num==1 and os.environ.get('TWIN_HINT_THEATER')=='1'
 if theater:sequence_rules.append('HX')
 for rule in sequence_rules:
    a=ID[rule[0]]
    mode=2 if rule[1]=='!' else 1
    for letter in rule[mode:]:
        b=ID[letter]
        k,h=node(a),node(b)
        p=q.shortest(k,h)
        assert p,(num,k,h)
        coords=[]
        for i,n in enumerate(p):
            e=q.edges[n][p[i-1]] if i else ''
            flag=2 if e=='warp' else int('ジャンプ' in e)
            coords.append([*q.points[n],flag])
        edges.append((a,b,mode,coords))
 sequence=[]
 for a,b,_,_ in edges:
    if a not in sequence:sequence.append(a)
    if b not in sequence:sequence.append(b)
 unhandled=set(q.special)-{node(s) for s in sequence}
 if not theater:unhandled.discard('W1X0')
 assert not unhandled,unhandled
 # Main nodes first, in playing order. Optional branches follow their main
 # course. Unlocked nodes can be selected directly from the touch screen.
 order=['123T456C','123T456C','123GT45*C','123T4G5CA','123T4G5C','1234T56CA','123TG456C','123T4567AC','12345678'][num-1]
 priority=list(map(ID.__getitem__,'H'+order+'abcdWX'))
 assert set(sequence)<=set(priority)
 nodes=[(v,*q.points[node(v)])for v in priority if v in sequence]
 if num==7 and os.environ.get('TWIN_SKY_GATE')=='1':
    sys.path.insert(0,str(S.parent/'scenery/growth'))
    import sky_gate
    sky_gate.append(q,nodes,edges)
 return nodes,edges,q.background['width'],q.background['height']
def arr(rows):
 return ','.join('{'+','.join(map(str,o))+'}' for o in rows)
def generate(dest=S/'Routes.hpp'):
 coords=[];stops=[];lands=[];links=[]
 for i in range(1,10):
    nodes,edges,width,height=graph(i)
    assert len(nodes)<=16
    lands.append((len(stops),len(nodes),len(links),len(edges),width,height))
    stops.extend(nodes)
    for a,b,m,points in edges:
        links.append((a,b,m,len(points),len(coords)))
        coords.extend(points)
 header='''#pragma once
// Generated locally from route points and corresponding scene matrices.
struct Point { short x,y,mode; };
struct Stop { short id,x,y; };
struct Link { u8 from,to,gate,len; u16 path; };
struct Region { u16 start,count,link,nlinks,width,height; };
'''
 for n,t,rows in [('paths','Point',coords),('stops','Stop',stops),('links','Link',links),('regions','Region',lands)]:
    header+='static constexpr '+t+' '+n+'[]={\n'+',\n'.join(arr(rows[j:j+6]) for j in range(0,len(rows),6))+'\n};\n'
 dest.write_text(header)
 print(len(stops),'map positions,',len(links),'connections,',len(coords),'path points')
if __name__=='__main__':generate()
