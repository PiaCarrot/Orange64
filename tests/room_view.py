"""Capture and time all through-Mikan room layouts and representative conversations."""
import csv
import os
from pathlib import Path
from statistics import mean
import n64
from record import save_picture


def check_lab_mat(data,pitch,shot):
    # Each warp leaves the other half of the runner clear. Use the bare
    # half to find the rug, then check for the blue-grey fascia beneath it.
    # A detached rug two tiles past the door has only dark backdrop below.
    x=132 if shot==69 else 82
    def rgb(y):
        i=pitch*y+x*8
        return data[i+2],data[i+1],data[i]
    red=[]
    for y in range(136,226):
        r,g,b=rgb(y)
        if r-g>88 and r-b>75:red.append(y)
    assert len(red)>10,('missing lab mat',shot,len(red))
    support=0
    for y in range(red[-1]+2,red[-1]+10):
        r,g,b=rgb(y)
        support+=b>90 and g>82 and b>=r
    assert support>=3,('detached lab mat',shot,red[-1],support)


def run():
    out=Path(os.getenv('IW_REPLAY_DIR','build/room-view'))
    out.mkdir(parents=True,exist_ok=True)
    last=-1
    frames=[]
    seen={}
    n64.start(os.getenv('IW_ROM','RoomView.z64'))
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
                assert total>=114 and shot<total and tick<6,(shot,tick,total)
                assert last+1==shot*6+tick,(last,shot,tick)
                last+=1
                log.writerow((shot,tick,work/10))
                # Keep the final three warm frames and exclude loading.
                if tick>=3:frames.append(work/10)
                if tick!=5:continue
                # Compare full game pixels, excluding the telemetry row.
                # Revisit the previous rooms after swapping atlases and
                # rendering a different staged model in the lab.
                if shot in (0,14,15,65):
                    seen[shot]=bytes(data[pitch:])
                elif shot in (34,35,36,38,67,68):
                    prior={34:14,35:0,36:15,38:14,67:0,68:65}[shot]
                    assert seen[prior]==bytes(data[pitch:]), ('stale atlas',shot,prior)
                if shot in (69,70):check_lab_mat(data,pitch,shot)
                if 80<=shot<=102:
                    # The pool has no fourth wall. Looking out through the
                    # entrance used to show the navy clear color in a band
                    # across the top. Scattered rock pixels also match.
                    clear=sum(data[i:i+3]==bytes((72,40,32))
                              for y in range(2,14)
                              for i in range(y*pitch+8*8,y*pitch+8*306,8))
                    assert clear<160,('open gym wall',shot,clear)
                save_picture(out/f'{shot:02}.png',frame)
                if (shot+1)%8==0:
                    costs=frames[-24:]
                    print(f'Rooms {shot-7} to {shot}, {mean(costs):.2f} ms mean, {max(costs):.1f} ms peak',flush=True)
                if shot+1==total:break
            else:
                if frame:save_picture(out/'failure.png',frame)
                raise AssertionError(last)
    finally:
        n64.finish()
    assert len(frames)==total*3
    print(f'{total} room views, {mean(frames):.2f} ms mean, {max(frames):.1f} ms peak')


if __name__=='__main__':
    run()
