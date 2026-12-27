"""Check the native wardrobe loader and actor renderer on the 8 MiB target.

Run make -f tests/wardrobe_view.mk Wardrobe.z64, then this script. Configure
IW_CORE_DIR as for the other N64 tests. Set IW_REPLAY_DIR for screenshots.
"""
from pathlib import Path
import os
import re

import n64
from record import save_picture


def expected():
    listing=Path('src/coaches.inc').read_text()
    rows=re.findall(r'    \{(\d+),(\d+),(\d+),(\d+),(\d+)\}, // (\w+)',listing)
    owners=dict(re.findall(r'    \{(\d+),\d+,\d+,\d+\}, // (\w+)',listing))
    assert len(rows)==int(re.search(r'COACH_COUNT=(\d+)',listing).group(1))
    result={}
    for i,(start,mesh,_,face,_,label) in enumerate(rows,1):
        value=0
        if int(mesh) and not int(face):
            blob=Path('art/trainers',owners[start]+'.model').read_bytes()[-16384:]
            value=2166136261
            for index in (3,1,0,2):
                for byte in blob[index*4096:(index+1)*4096]:
                    value=((value^byte)*16777619)&0xffffffff
        result[i]=(label,value)
    return result


def run():
    records=expected()
    out=Path(os.environ['IW_REPLAY_DIR']) if os.getenv('IW_REPLAY_DIR') else None
    if out:out.mkdir(parents=True,exist_ok=True)
    current=None
    first=None
    seen=set()
    n64.start(os.getenv('IW_ROM','Wardrobe.z64'))
    try:
        for _ in range(4000):
            frame=n64.advance(set())
            if not frame:continue
            data,_,_,pitch=frame
            code,a,b,phase,lo,mid,hi,lo2,mid2,hi2=[
                sum((data[8*(13+k*28+i*2)+2]>127)<<i for i in range(12))
                for k in range(10)]
            if code!=0xa57 or current==(a,b,phase):continue
            current=a,b,phase
            if first is None:first=a
            assert a!=b and 0<=phase<4,current
            for role,digest in ((a,lo|mid<<12|hi<<24),(b,lo2|mid2<<12|hi2<<24)):
                name,want=records[role]
                assert digest==want,(name,hex(digest),hex(want))
                # On an odd-sized roster the final partner wraps to the first.
                if len(records)%2 and role==b==first:continue
                assert (role,phase) not in seen,current
                seen.add((role,phase))
            if out:save_picture(out/f'{a:03d}-{b:03d}-{phase}.png',frame)
            if len(seen)==len(records)*4:
                n=sum(bool(signature) for _,signature in records.values())
                print(f'{len(records)} actors at four angles, {4*n} decoded pages matched their source models.')
                return
        if frame:save_picture((out or Path('build'))/'wardrobe-failure.png',frame)
        raise AssertionError(f'Native wardrobe test stalled at {current}')
    finally:
        n64.finish()


if __name__=='__main__':
    run()
