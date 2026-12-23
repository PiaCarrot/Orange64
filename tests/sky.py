"""Check the night sky in the actual 320x240 field over Route 49 North."""
import os
from pathlib import Path
import n64
from record import save_picture

def clusters(points):
    blobs=[]
    while points:
        todo=[points.pop()]
        blob=[]
        while todo:
            x,y=todo.pop()
            blob.append((x,y))
            for a in range(x-1,x+2):
                for b in range(y-1,y+2):
                    if (a,b) in points:
                        points.remove((a,b))
                        todo.append((a,b))
        blobs.append(blob)
    return blobs

def check():
    # Night entry at 22:00 can roll an automatic shower (e.g. Tuesday).
    # At 22:28 the first 12 possible entry seconds are clear on all weekdays.
    os.environ["IW_TIME"]="22:28:00"
    n64.start("IslandWalker64.z64")
    sky=[]
    try:
        # The denser forest now hides both accent stars over the house.
        # Head for the shallows with a clear horizon and wait for the title
        # and camera to settle. Sample one green value per field pixel.
        approach=n64.inputs(["coast"])[:12]+["38,20,23"]
        for k,group in enumerate(approach+["180"]):
            intervals,*keys=map(int,group.split(","))
            for tick in range(intervals):
                frame=n64.advance(set(keys))
                if k==len(approach) and tick>=32 and tick%2==0:
                    raw,w,h,pitch=frame
                    assert (w,h,pitch,n64.pix)==(640,240,2560,1)
                    sky.append(raw[1:pitch*68:8])
        save_picture(Path("build/sky-check.png"),frame)
        # Ignore dim cloud drift and tiny quantization changes. Each of
        # the two in-view accents must pulse in its own compact region.
        changed={(i%320,i//320) for i,p in enumerate(zip(*sky))
                 if max(p)>98 and max(p)-min(p)>20}
        blobs=clusters(changed)
        assert len(blobs)==2 and all(2<=len(b)<=24 for b in blobs),list(map(len,blobs))
        assert min(x for b in blobs for x,y in b)<40
        assert max(x for b in blobs for x,y in b)>200
        print("Night sky verified, two twinkles,",sum(map(len,blobs)),"bright changing pixels")
    finally:
        n64.finish()

if __name__=="__main__":
    check()
