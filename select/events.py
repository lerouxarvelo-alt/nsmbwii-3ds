"""Translate the extracted positions and map-event suggestions to small tables."""
import json, os
from pathlib import Path
S=Path(__file__).resolve().parent
OUT=Path(os.environ.get('NSMB_DUAL_OUT',S.parent))
def emit(dest=None):
    src=json.loads((OUT/'scenery/events/events.json').read_text())
    assert src['columns']==4 and src['stride']==[32,32]
    groups=[];points=[];flags=[]
    for w in range(1,10):
        region=src['worlds'][str(w)]
        for s in (22,24):flags.append(region['flags'].get(str(s),[-1,-1]))
        for j,row in enumerate(region['patrols']):
            gate=(row['clearAny']+[0])[:2]
            path=row['path']
            assert 1<len(path)<256 and j<4
            groups.append([w,j,*gate,['loop','trap','bounce','shot','leap'].index(row['motion']),len(path),len(points)])
            points.extend(path)
    def array(t,k,l):
        return 'static constexpr '+t+' '+k+'[]={\n'+',\n'.join('    {'+','.join(map(str,d))+'}' for d in l)+'\n};\n'
    dest=dest or S/'EventPoints.hpp'
    text='#pragma once\n'+array('Pixel','banners',flags)+array('Pixel','waypoints',points)+array('Patrol','patrols',groups)
    if os.getenv('TWIN_MAP_PROPS')=='1':
        props=json.loads((OUT/'scenery/events/Props.json').read_text())
        if props['patch']!=[0,416,256,96]:raise ValueError('Expected a 3-row sheet')
        locs=[]
        for i in range(1,10):
            places=props['positions'].get(str(i),{})
            for actor in ('tower','castle','ship'):
                locs.append(places.get(actor,[-1,-1,0,0]))
        bridge=props['bridge']
        steps=[[int(item['tick']),int(item['height'])] for item in bridge['landings']]
        if len(steps)!=16 or steps[-1][1]!=0 or any(b[0]<=a[0] or b[1]>=a[1] for a,b in zip(steps,steps[1:])):
            raise ValueError('Unexpected bridge animation')
        text+='struct Area {short x,y,width,height;};\n'+array('Area','places',locs)
        text+='static constexpr int bridgeTime='+str(int(bridge['duration']))+';\n'+array('Pixel','planks',steps)
    if os.getenv('TWIN_MAP_ACTION')=='1':
        text+=(OUT/'scenery/events/Action.inc').read_text()
    dest.write_text(text)
if __name__=='__main__': emit()
