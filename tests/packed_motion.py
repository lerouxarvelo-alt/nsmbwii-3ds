"""Compare the C++ decoder and optional linked data to uncompressed sampled poses.

Use a temporary host program so the test checks both the Python encoder and
the inline, allocation-free decoder. No authored samples are stored here.
"""
import argparse
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'powerups/tools'))
import motion


def original(source):
    for name,clip in list(motion.read(source))+list(motion.suits(source)):
        count=40 if name in ('carryP_start','P_carryP_start') else 318 if name in ('carryP_wait','P_carryP_wait') else clip.end
        rows=[]
        for t in range(count+1):
            row=motion.frame(clip,t*clip.end/count)
            if name in ('P_carryP_waitL','P_carryP_waitR'):
                row[61]-=round(3.06*1024)
            rows.append(row)
        yield name,rows


def verify(data, header, binary=None):
    expected=bytearray()
    names=[]
    stored=0
    for name,frames in data:
        names.append('&poses::'+name)
        for f in frames:
            expected+=struct.pack('<84h',*f)
        columns,words,stride=motion.pack_rows(frames)
        assert len(words)==stride*len(frames)+1
        fields=b''.join(struct.pack('<hH',*c) for c in columns)
        values=struct.pack('<%dH'%len(words),*words)
        stored+=len(fields)+len(values)
        if binary is not None:
            assert fields in binary and values in binary, name
    with tempfile.TemporaryDirectory() as d:
        path=Path(d)
        code='''#include <cstdio>
#include "WiiTracks.hpp"
int main() {
    const poses::Table* clips[]={'''+','.join(names)+'''};
    for (auto s:clips)
        for (int i=0;i<=s->last;i++) {
            short values[84];
            for(int j=83;j>=0;j--)values[j]=s->columns[j].read(s->row(i));
            if(std::fwrite(values,2,84,stdout)!=84)return 1;
        }
}'''
        (path/'poses.cpp').write_text(code)
        subprocess.run(['c++','-std=c++17','-O2','-I',str(header.parent),
                        '-I',str(ROOT/'powerups/src'),str(path/'poses.cpp'),
                        '-o',str(path/'test')],check=True)
        output=subprocess.check_output([str(path/'test')])
        assert len(output)==len(expected), 'wrong frame count'
        if output!=expected:
            bad=next(i//2 for i,(a,b) in enumerate(zip(output,expected)) if a!=b)
            raise AssertionError('mismatch at frame %d component %d'%divmod(bad,84))
    print('PASS',len(names),'clips,',len(expected)//168,'frames,',len(expected)//2,
          'exact samples.',len(expected),'raw bytes to',stored,'packed')


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('--headers',type=Path)
    p.add_argument('--code',type=Path)
    a=p.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        folder=Path(tmp)
        if a.headers:
            header=a.headers/'WiiTracks.hpp'
        else:
            header=folder/'WiiTracks.hpp'
            motion.write(header,a.source)
        data=list(original(a.source))
        assert len(data)==65 and sum(len(v) for _,v in data)==3570
        verify(data, header, a.code.read_bytes() if a.code else None)
        # All-constant rows have zero stride. Exercise 16-bit signed ranges
        # crossing word boundaries and true aliases in adjacent components.
        varied=[[(-32768,32767,-10)[(i+r)%3] if i%5 else r for i in range(84)] for r in range(3)]
        edge=[('constant',[[-4]*84]*2),('wide',varied)]
        with (folder/'WiiTracks.hpp').open('w') as f:
            print('#include "PoseTrack.hpp"\nnamespace poses {',file=f)
            for name,frames in edge:
                motion.emit_table(lambda s:print(s,file=f), name, frames)
            print('}',file=f)
        verify(edge,folder/'WiiTracks.hpp')


if __name__=='__main__':
    main()
