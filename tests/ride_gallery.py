"""Capture clean Fly, Surf and Dive field frames with the native test cartridge.

make -f tests/ride_gallery.mk ride-gallery
Optionally override RIDE_FRAMES and RIDE_ALBUM for out-of-tree output.
"""
import csv
import os
from pathlib import Path
import n64
from record import save_picture


def record():
    out=Path(os.getenv('IW_REPLAY_DIR','build/rides'))
    out.mkdir(exist_ok=True,parents=True)
    modes=('Fly','Surf','Dive')
    rigs=('Back','Shared board','Coin board','Balloons','Glider','Hanging')
    n64.start(os.getenv('IW_ROM','RideGallery.z64'))
    prev=None
    pending=None
    counts=[0]*3
    changed=0
    try:
        with (out/'views.csv').open('w',newline='',buffering=1) as fp:
            rows=csv.writer(fp)
            rows.writerow(('move','id','view','via','rig','image'))
            for tick in range(30000):
                frame=n64.advance(set())
                if not frame:continue
                data,w,h,pitch=frame
                if (w,h)!=(640,240):continue
                magic,trip,species,view,flags,style=[
                    sum((data[8*(13+48*k+4*i)+2]>127)<<i for i in range(12))
                    for k in range(6)]
                if tick-changed>500:
                    save_picture(out/'timeout.png',frame)
                    raise TimeoutError((tick,prev,pending))
                if magic==0x5ad:
                    if trip==len(modes):
                        assert not pending
                        print('Captured',sum(counts),'rides',dict(zip(modes,counts)),tick,'VI')
                        return
                    mark=(trip,species,view,flags,style)
                    assert pending in (None,mark),(tick,pending,mark)
                    pending=mark
                elif pending is not None:
                    trip,species,view,flags,style=pending
                    assert 0<=trip<len(modes) and species>0 and view<3 and flags>0
                    if prev:
                        assert pending>prev and (prev[2]+1)%3==view,(tick,pending,prev)
                        assert not view or prev[:2]==pending[:2]
                    name=f'{modes[trip]}-{species:03}-{view+1}.png'
                    save_picture(out/name,frame)
                    rig='Tow' if style&8 else rigs[style]
                    rows.writerow((modes[trip],species,view+1,flags,rig,name))
                    if not view:
                        counts[trip]+=1
                        print(tick,modes[trip],species,rig)
                    prev,pending,changed=pending,None,tick
            raise TimeoutError(prev)
    finally:
        n64.finish()


if __name__=='__main__':
    record()
