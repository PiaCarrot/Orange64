"""Render selected attack beats at their actual 30 Hz animation rate.

C-down in Features.z64 selects the comparison strip in features.c.
IW_SAMPLE_FIRST and IW_SAMPLE_END are zero-based and end-exclusive.
"""
from pathlib import Path
from statistics import median
import csv
import zlib
import os
import re
import n64
from music_sweep import read
from record import save_picture


def run():
    out = Path(os.getenv("IW_REPLAY_DIR","build/effects"))
    out.mkdir(parents=True,exist_ok=True)
    scenes = Path("tests/features.c").read_text().split("scenes[]={",1)[1].split("};",1)[0]
    cases = re.findall(r"\{BD_(\w+),(\d)\}",scenes)
    start = int(os.getenv("IW_SAMPLE_FIRST","0"))
    end = int(os.getenv("IW_SAMPLE_END",str(len(cases))))
    assert 0<=start<end<=len(cases)
    n64.start(os.getenv("IW_ROM","Features.z64"))
    work = []
    compare = os.getenv("IW_PICTURE_CHECK")=="1"
    signatures = []
    current = -1
    last = -1
    beats = (165,340,530,720,910,1090,1220,1440)
    try:
        for _ in range(198):
            n64.advance(set())
        # Release the entry button before skipping. A fast first frame
        # can otherwise send C-down a second time and reset the strip.
        trigger = {21,6} if os.getenv("IW_LATE")=="1" else {21}
        skip = 14
        for vi in range(end*460):
            press = trigger if vi<9 else set()
            if 0<=current<start and vi>=skip:
                press = {20}
                skip = vi+10
            frame = n64.advance(press)
            if not frame:
                continue
            k,t,cost,pct,scene,hud,free = read(frame)
            k -= 2048
            if k<0 and current<0 and vi<44:
                continue
            if k==0 and current==len(cases)-1:
                break
            if k==end:
                break
            assert 0<=k<end and k in (current,current+1),(k,current,vi,t)
            if k!=current:
                current = k
                last = -1
                saved = set()
                name,style = cases[k]
                label = f"{k:02d}-{name.lower()}-{style}"
                if k>=start:
                    print(label,vi,flush=True)
            if last==t:
                assert vi-last_vi<60,(k,t)
                continue
            assert last+1==t,(k,last,t)
            assert free>0 and cost>0,(k,t,cost,free)
            last,last_vi=t,vi
            if k<start:
                continue
            work.append((k,t,cost,free,scene,hud,pct,vi))
            if compare:
                # Ignore the top fourteen lines occupied by performance
                # counters, including their filtered neighboring pixels.
                data,width,height,pitch=frame
                crc=zlib.crc32(memoryview(data)[14*pitch:])
                signatures.append((k,t,crc))
                saved.add(4)
                continue
            for i,p in enumerate(beats):
                if pct>=p and i not in saved:
                    save_picture(out/f"{label}-{i}.png",frame)
                    saved.add(i)
        assert current==end-1 and 4 in saved
    finally:
        n64.finish()
    if compare:
        with (out/"pictures.csv").open("w",newline="") as f:
            csv.writer(f).writerows(signatures)
    with (out/"timings.csv").open("w",newline="") as f:
        log=csv.writer(f)
        log.writerow(("case","frame","work_100us","free_2k","scene_100us","hud_100us","progress","vi"))
        log.writerows(work)
    print(len(work),"frames, free",min(v[3] for v in work)*2,"KiB, median %.1f ms, P95 %.1f ms"%(median(
          v[2] for v in work)*.1, sorted(v[2] for v in work)[int(.95*len(work))]*.1))


if __name__=="__main__":
    run()
