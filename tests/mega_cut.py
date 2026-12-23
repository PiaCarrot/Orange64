"""Capture a real Mega turn and its sound, using the 4 MiB playtest ROM."""
import os
from pathlib import Path
import sys
import subprocess
from record import n64, save_picture


def capture(name='single',path=Path('build/prism')):
    path.mkdir(parents=True,exist_ok=True)
    seq = '180 14,11 44 10 20 11,3 1050 12,12 20 13,0 20'.split()
    if name=='double':
        seq=n64.inputs(['megaduo'])
        seq=seq[:max(j for j,v in enumerate(seq) if ',' in v)]
    elif name=='y':
        # Rental Charizard starts with X. Open its held-item list and
        # move down one row to equip Charizardite Y, then leave both menus.
        seq=('180 14,11 44 10,5 14 10,5 18 12,0 22 10,0 30 10,5 18 12,0 22 '
             '10,5 15 10,0 22 10,1 21 10,1 20 11,3 1050 12,12 20 13,0 20').split()
    elif name!='single':
        seq=name.split() # explicit controller sequence before the last A press
    raw=path/'audio.raw'
    n64.start(os.getenv('IW_ROM','IslandWalker64.z64'),raw)
    movie=path/'video.mp4'
    process=None
    try:
        for s in seq:
            n,*buttons=map(int,s.split(','))
            for _ in range(n):frame=n64.advance(set(buttons))
        save_picture(path/'command.png',frame)
        start=n64.audio_out.tell()
        process=subprocess.Popen(['ffmpeg','-loglevel','error','-y','-f','rawvideo','-pixel_format','bgr0',
             '-framerate','30','-video_size','640x240','-i','pipe:0','-vf',
             'scale=960:720:flags=neighbor,setsar=1,format=yuv420p','-c:v','libx264',
             '-preset','veryfast','-crf','13',str(movie)],stdin=subprocess.PIPE)
        frames=int(os.getenv('IW_FRAMES','177'))
        for i in range(frames):
            for _ in range(2):frame=n64.advance({0} if i<6 else set())
            process.stdin.write(frame[0])
            if not i%3:save_picture(path/f'p{i:03d}.png',frame)
        refresh,rate=n64.timing()
    finally:
        n64.finish()
        if process:
            process.stdin.close()
            assert process.wait()==0
    hz=round(rate*60/refresh)
    duration=frames/30
    drift=(raw.stat().st_size-start)/4/hz-duration
    print(name,'seconds',duration,'audio drift',round(drift,4))
    assert abs(drift)<.12
    subprocess.run(['ffmpeg','-loglevel','error','-y','-i',str(movie),'-f','s16le','-ar',str(hz),
        '-ac','2','-skip_initial_bytes',str(start),'-i',str(raw),'-codec:v','copy','-c:a','aac',
        '-b:a','128k','-ar','44100','-af','apad','-t',str(duration),'-movflags','+faststart',
        str(path/'Mega-Evolution.mp4')],check=True)


if __name__=='__main__':
    capture(sys.argv[1] if len(sys.argv)>1 else 'single',
            Path(sys.argv[2]) if len(sys.argv)>2 else Path('build/prism'))
