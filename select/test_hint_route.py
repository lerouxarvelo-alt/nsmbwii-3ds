"""Exercise W1X0 and the original fallback graph against the normal trip planner."""
import os
from pathlib import Path
import subprocess
import sys

import routes

KIT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(KIT/'scenery'))
from host import TMP,compile_cpp

DRIVER=r"""
#include <cassert>
using u8=unsigned char;
using u16=unsigned short;
using u32=unsigned;
#include "SaveFormat.hpp"
#include "Travel.hpp"

int main(){
    Journal j{};
    j.magic=magic;j.format=revision;j.seq=1;
    auto& r=j.slots[0];
    r.world=1;r.active=1;r.node=r.events[1]=46;
    j.crc=checksum(j);
    assert(valid(j));
    auto& g=land(1);
    assert(nearby(r,1,1,-1,0)==0);
    assert(nearby(r,1,0,1,0)==1);
    assert(!mainCourse(46)&&!unlocked(r,1,2));
#if TWIN_HINT_THEATER
    assert(indexOf(g,46)==13&&unlocked(r,1,46)&&resumeAt(r,1)==46);
    assert(nearby(r,1,0,-1,0)==46&&nearby(r,1,0,0,-1)==-1);
    assert(nearby(r,1,46,0,1)==0);
    for(int i=0;i<2;++i){
        int from=i?46:1,to=i?1:46;
        Trip t{};t.reset(stop(g,indexOf(g,from)));
        assert(t.plan(r,1,from,to)&&t.length==2);
        int reached=-1;
        for(int tick=0;tick<200&&t.active;++tick)t.advance(reached);
        auto& target=stop(g,indexOf(g,to));
        assert(!t.active&&reached==to&&t.x==target.x&&t.y==target.y);
    }
#else
    assert(indexOf(g,46)<0&&!unlocked(r,1,46)&&resumeAt(r,1)==1);
#endif
}
"""

def check(enabled):
    os.environ['TWIN_HINT_THEATER']=str(int(enabled))
    folder=TMP/('spot-check-'+str(int(enabled)))
    folder.mkdir(exist_ok=True,parents=True)
    routes.generate(folder/'Routes.hpp')
    for name in ('Travel.hpp','SaveFormat.hpp'):
        (folder/name).write_bytes((KIT/'modules/map'/name).read_bytes())
    src=folder/('hint'+str(int(enabled))+'.cpp')
    src.write_text('#define TWIN_HINT_THEATER '+str(int(enabled))+'\n'+DRIVER)
    subprocess.run([str(compile_cpp(src))],check=True)
    return [routes.graph(i) for i in range(1,10)]


if __name__=='__main__':
    old=check(False)
    new=check(True)
    assert old[1:]==new[1:]
    assert old[0][0]==new[0][0][:-1] and old[0][1]==new[0][1][:-1]
    assert new[0][1][-1][:3]==(0,46,1) and len(new[0][1][-1][3])==5
    print('W1X0 arrival, departure, saved node and disabled fallback passed.')
