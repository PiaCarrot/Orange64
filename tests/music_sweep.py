"""Check that each live SF64 program plays during the 8 MiB doubles test.
From the project root, build Features.z64 using tests/features.mk and run
IW_DRAM=8 /usr/bin/python3 tests/music_sweep.py. No desktop synth required.
"""
import os
import sys
from pathlib import Path
from statistics import mean
from array import array
import n64
from record import save_picture
sys.path.insert(0, "tools")
from audio.score_names import ONE_SHOTS, TRACKS

def read(frame):
    data,width,height,pitch=frame
    assert (width,height,pitch)==(640,240,2560)
    return [sum(((data[(6+5*(k//6))*pitch+8*(13+(k%6)*48+4*i)+2]>127)<<i)
                for i in range(12)) for k in range(7)]


def run():
    out=Path("build/score-stress")
    out.mkdir(exist_ok=True)
    raw=out/"game.raw"
    n64.start(os.getenv("IW_ROM","Features.z64"),raw)
    songs=[[] for _ in TRACKS]
    last=-1
    try:
        for _ in range(198):
            n64.advance(set())
        for vi in range(250*len(songs)+100):
            frame=n64.advance({22} if vi<10 else set())
            if not frame or vi<5 or vi%2:continue
            k,clock,work,update,draw,_,free=read(frame)
            if k==0 and last==-1 and clock>14:continue
            if k>=len(songs) or k>last+1:continue
            if k==0 and last==len(songs)-1:break
            assert k>=last and vi<260+240*(k+1),(vi,k,last,clock)
            if k>last:
                last=k
                save_picture(out/("%02d.png"%k),frame)
            songs[k].append((n64.audio_out.tell(),work,update,free*2))
    finally:
        n64.finish()
    assert last==len(songs)-1
    data=raw.read_bytes()
    for k,samples in enumerate(songs):
        # The shortest medal cue ends at 1.13 s. Allow the 1/3 second
        # crossfade and queued AI buffers to drain, then check its attack
        # and sustain while it is still playing. Retain the later window
        # for loops, and check clipping across both windows for one-shots.
        assert len(samples)>70,(k,len(samples))
        once=TRACKS[k] in ONE_SHOTS
        a=samples[18 if once else 41][0]
        b=samples[34 if once else 70][0]
        assert b>a,(k,a,b)
        pcm=array("h",data[a:b])
        rms=mean(v*v for v in pcm)**.5
        peak=max(map(abs,array("h",data[a:samples[70][0]]))) if once else max(map(abs,pcm))
        assert rms>120 and peak<32767,(TRACKS[k],rms,peak)
        print("%02u %-20s rms %4u peak %5u free %3u KiB"%(k,TRACKS[k],rms,peak,min(s[3] for s in samples)))
    values=[s for song in songs for s in song]
    print("Checked",len(songs),"scores in",len(values),"samples. Minimum free",min(s[3] for s in values),
          "KiB. Median work",sorted(s[1] for s in values)[len(values)//2]*.1,"ms.")


if __name__=="__main__":
    run()
