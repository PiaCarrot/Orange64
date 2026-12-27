"""Check all chart destinations, twenty district projections, travel and stale restore."""
import csv
import os
from pathlib import Path
from statistics import mean
import n64
from record import save_picture


def run():
    out=Path(os.getenv('IW_REPLAY_DIR','build/chart-view'))
    out.mkdir(parents=True,exist_ok=True)
    # Two passes over every area and four extra scenes, including a return
    # to the first landing after the district texture cache has changed.
    expected=2*51+4
    last=-1
    frames=[]
    reference={}
    n64.start(os.getenv('IW_ROM','ChartView.z64'))
    try:
        with (out/'frames.csv').open('w',newline='',buffering=1) as fp:
            log=csv.writer(fp)
            log.writerow(('scene','tick','work_ms'))
            for cycle in range(5000):
                frame=n64.advance(set())
                if not frame:continue
                data,_,_,pitch=frame
                magic,shot,tick,work,total=[
                    sum((data[8*(13+k*48+i*4)+2]>127)<<i for i in range(12))
                    for k in range(5)]
                if magic!=0x95b or last==shot*4+tick:
                    if cycle>350 and last<0:
                        save_picture(out/"failure.png",frame);raise AssertionError("missing first frame")
                    continue
                assert total==expected and shot<total and tick<4,(shot,tick,total)
                assert last+1==shot*4+tick,(last,shot,tick)
                last+=1
                log.writerow((shot,tick,work/10))
                # Keep the final two warm frames and exclude loading.
                if tick>=2:frames.append(work/10)
                if tick!=3:continue
                save_picture(out/f'{shot:02}.png',frame)
                # Compare a round trip without the metadata rows.
                if shot==0:reference[shot]=data[2*pitch:]
                if shot==total-4:assert data[2*pitch:]==reference[0],shot
                if (shot+1)%6==0 or shot+1==total:
                    count=shot%6+1
                    costs=frames[-2*count:]
                    print(f'Chart {shot+1-count} to {shot}, {mean(costs):.2f} ms mean, {max(costs):.1f} ms peak',flush=True)
                if shot+1==total:break
            else:
                if frame:save_picture(out/'failure.png',frame)
                raise AssertionError(last)
    finally:
        n64.finish()
    assert len(frames)==expected*2
    print(f'{len(frames)} warm frames, {mean(frames):.2f} ms mean, {max(frames):.1f} ms peak')


if __name__=='__main__':
    run()
