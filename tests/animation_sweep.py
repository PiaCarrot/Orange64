"""Check all 569 move previews under the 4 MiB memory limit.

Build Features.z64 with tests/features.mk. C-Right starts sequential
playback. All party and box data are kept resident throughout the run.
"""
from pathlib import Path
import os
import csv
from statistics import median
import n64
from music_sweep import read
from record import save_picture

def run():
    out = Path(os.getenv("IW_REPLAY_DIR","build/animation-stress"))
    out.mkdir(parents=True,exist_ok=True)
    n64.start(os.getenv("IW_ROM","Features.z64"))
    samples = []
    current = 0
    frame_id = -1
    total = 569
    try:
        for _ in range(198):
            n64.advance(set())
        for vi in range(total*440):
            frame = n64.advance({23} if vi<10 else set())
            if not frame:
                continue
            k,t,work,pct,scene,hud,free = read(frame)
            k -= 1024
            if k<1 and vi<44:
                continue
            if k==1 and current==total:
                break
            assert 1<=k<=total and k in (current,current+1),(vi,current,k)
            if k!=current:
                if current:
                    assert coverage[1] and frame_id>9,(current,frame_id,coverage)
                current = k
                frame_id = -1
                coverage = [False]*4
                if k%25==0 or k==1:
                    print(k,"of",total,"VI",vi,flush=True)
            if frame_id==t:
                assert vi-last_vi<60, (k,t,vi)
                continue
            assert frame_id+1==t,(k,frame_id,t,vi)
            last_vi=vi
            frame_id=t
            assert free>0 and work>0,(k,t,free,work)
            samples.append((k,t,pct,vi,work,scene,hud,free*2))
            for i,p in enumerate((220,565,830,1210)):
                if not coverage[i] and pct>=p:
                    save_picture(out/(f"{k:03d}-{i}.png"),frame)
                    coverage[i]=True
    finally:
        n64.finish()
        with (out/"timings.csv").open("w",newline="") as f:
            writer=csv.writer(f)
            writer.writerow(("move","frame","progress","vi","work_100us","scene_100us","hud_100us","free_kib"))
            writer.writerows(samples)
    assert current==total and coverage[1]
    ms=[v[4]*.1 for v in samples]
    print("Checked",current,"move IDs and",len(samples),"unique frames.")
    print("Minimum free",min(v[-1] for v in samples),"KiB, median work %.1f ms, P95 %.1f ms, maximum %.1f ms"%(
          median(ms),sorted(ms)[int(.95*len(ms))],max(ms)))

if __name__=="__main__":
    run()
