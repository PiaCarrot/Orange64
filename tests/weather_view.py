"""Capture and time the same eight 320x240 views in each field weather."""
import csv
import os
from pathlib import Path
from statistics import mean
import n64
from record import save_picture


def run():
    out=Path(os.getenv('IW_REPLAY_DIR','build/weather-view'))
    out.mkdir(parents=True,exist_ok=True)
    last=-1
    frames=[]
    n64.start(os.getenv('IW_ROM','WeatherView.z64'))
    try:
        with (out/'frames.csv').open('w',newline='',buffering=1) as fp:
            log=csv.writer(fp)
            log.writerow(('scene','tick','work_ms'))
            for _ in range(5000):
                frame=n64.advance(set())
                if not frame:continue
                data,_,_,pitch=frame
                magic,shot,tick,work,total=[
                    sum((data[8*(13+k*48+i*4)+2]>127)<<i for i in range(12))
                    for k in range(5)]
                if magic!=0x951 or last==shot*6+tick:continue
                assert total==72 and shot<total and tick<6,(shot,tick,total)
                assert last+1==shot*6+tick,(last,shot,tick)
                last+=1
                log.writerow((shot,tick,work/10))
                # Keep the final three warm frames and exclude loading.
                if tick>=3:frames.append(work/10)
                if tick!=5:continue
                save_picture(out/f'{shot:02}.png',frame)
                if (shot+1)%8==0:
                    costs=frames[-24:]
                    print(f'Weather {shot//8}, {mean(costs):.2f} ms mean, {max(costs):.1f} ms peak',flush=True)
                if shot+1==total:break
            else:
                if frame:save_picture(out/'failure.png',frame)
                raise AssertionError(last)
    finally:
        n64.finish()
    assert len(frames)==72*3


if __name__=='__main__':
    run()
