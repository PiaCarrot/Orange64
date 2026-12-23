"""Record the actual N64 battle badge cycle, from title-screen controls."""
from record import n64,save_picture
from pathlib import Path
import sys,subprocess

def capture(group):
    out=Path("build/badges")/group
    out.mkdir(parents=True,exist_ok=True)
    n64.start("IslandWalker64.z64")
    try:
        if group=='solo':
            seq="180 14,11 44 10 20 11,3 1050 12,12 20 13,0 20 13,0 955".split()
        elif group=='duo':
            seq=n64.inputs(['megaduo'])
        elif group=='boss':
            seq='180 14,11 44 10,6 18 10,6 22 11,3 780 300 165'.split()
        else:
            raise ValueError(group)
        for j,g in enumerate(seq):
            n,*keys=map(int,g.split(','))
            for _ in range(n):frame=n64.advance(set(keys))
            if group=='boss' and j>5:save_picture(out/f"boss-{j}.png",frame)
        save_picture(out/'idle.png',frame)
        proc=subprocess.Popen(['ffmpeg','-loglevel','error','-y','-f','rawvideo','-pixel_format','bgr0',
             '-framerate','30','-video_size','640x240','-i','pipe:0','-vf',
             'scale=960:720:flags=neighbor,setsar=1,format=yuv420p','-c:v','libx264',
             '-preset','veryfast','-crf','13',str(out/'preview.mp4')],stdin=subprocess.PIPE)
        for j in range(136):
            frame=n64.advance(set())
            frame=n64.advance(set())
            if j%13==0:save_picture(out/f'{j:03d}.png',frame)
            proc.stdin.write(frame[0])
        proc.stdin.close()
        assert proc.wait()==0
        for key in (0,5,21):
            for _ in range(10):n64.advance({key})
            for _ in range(17):frame=n64.advance(set())
            save_picture(out/f'command-{key}.png',frame)
    finally:n64.finish()
    print(group,'captured',flush=True)
if __name__=='__main__':capture(sys.argv[1])
