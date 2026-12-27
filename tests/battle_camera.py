"""A controller-only replay on the ordinary 8 MiB playtest cartridge.

Hold L, rotate and zoom via the analogue stick, cycle live subjects on R,
then release back to the same command. Captures use the untouched VI and
AI output. No hooks inside the game or instrumentation are needed.
"""
from pathlib import Path
import argparse
import os
import subprocess
import n64
from record import save_picture

L,R=10,11
def stick(x=0,y=0):
    return 100000+(100+x)*1000+100+y

def capture(dest,double=True):
    dest.mkdir(parents=True,exist_ok=True)
    raw=dest/'sound.raw'
    video=dest/'video.mp4'
    out=dest/'Battle-Camera.mp4'
    n64.start(os.getenv('IW_ROM','IslandWalker64.z64'),raw)
    encoder=None
    frames=0
    seen=set()
    def hold(n,*buttons,save=None):
        nonlocal frames
        for _ in range(n):
            frame=n64.advance(set(buttons))
            frame=n64.advance(set(buttons))
            if encoder:
                encoder.stdin.write(frame[0])
                frames+=1
        if save:
            save_picture(dest/(save+'.png'),frame)
            print(save,flush=True)
            if save.startswith('focus-'):seen.add(bytes(frame[0]))
    try:
        hold(86); hold(7,R); hold(18)
        if double:hold(6,7)
        hold(10); hold(6,3)
        hold(614 if double else 400)
        refresh,rate=n64.timing()
        start=n64.audio_out.tell()
        encoder=subprocess.Popen(['ffmpeg','-loglevel','error','-y','-f','rawvideo','-pixel_format','bgr0',
            '-framerate','30','-video_size','640x240','-i','pipe:0','-vf',
            'scale=960:720:flags=neighbor,setsar=1,format=yuv420p','-c:v','libx264',
            '-threads','3','-preset','veryfast','-crf','15',str(video)],stdin=subprocess.PIPE)
        hold(24,save='commands')
        hold(12,L,save='anchor')
        hold(25,L,stick(62,0),save='orbit')
        hold(9,L,stick(0,64),save='zoom')
        hold(14,L,stick(0,-55))
        for i in range(7 if double else 4):
            hold(5,L,R)
            hold(18,L,save='focus-'+str(i))
            if i==0:
                hold(13,L,stick(-62,39),save='near')
                hold(10,L,stick(-44,0))
                hold(5,L)
            else:
                hold(14,L,stick(39 if i%2 else -40,0),save='turn-'+str(i))
        hold(6,L,R); hold(18,L,save='all')
        hold(28,save='again')
        hold(6,0); hold(28,save='moves')
        hold(6,5);hold(16,save='move2')
        hold(7,12); hold(25,save='mega')
        hold(6,20);hold(26,save='info')
        hold(6,1);hold(21,save='back')
        assert len(seen)==(7 if double else 4)
        drift=(n64.audio_out.tell()-start)/(4*rate)-2*frames/refresh
        assert abs(drift)<.12,drift
    finally:
        n64.finish()
        if encoder:
            encoder.stdin.close()
            assert encoder.wait()==0
    subprocess.run(['ffmpeg','-loglevel','error','-y','-i',str(video),'-f','s16le','-ar',str(round(rate*60/refresh)),
        '-ac','2','-skip_initial_bytes',str(start),'-i',str(raw),'-c:v','copy','-c:a','aac',
        '-b:a','128k','-ar','44100','-af','apad','-t',str(frames/30),'-movflags','+faststart',str(out)],check=True)
    print('Rendered',frames,'frames',len(seen),'subjects. Audio delta',round(drift,4))

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('path',type=Path)
    p.add_argument('--single',action='store_true')
    args=p.parse_args()
    capture(args.path,not args.single)
