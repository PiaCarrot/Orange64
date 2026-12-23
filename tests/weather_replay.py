"""Controller-only Falling Stars replay with cartridge audio and native captures."""
from pathlib import Path
import os
import subprocess
import n64
from record import save_picture


def record():
    out=Path(os.getenv('IW_REPLAY_DIR','build/starfall'))
    out.mkdir(parents=True,exist_ok=True)
    audio=out/'sound.raw'
    silent=out/'silent.mp4'
    movie=out/'Falling-Stars.mp4'
    # Begin on the same clear night as sky.py so we also test switching
    # from the normal cove to the shower through Island Time.
    os.environ['IW_TIME']='22:28:00'
    n64.start(os.getenv('IW_ROM','IslandWalker64.z64'),audio)
    encoder=subprocess.Popen([
        'ffmpeg','-loglevel','error','-y','-f','rawvideo','-pixel_format','bgr0',
        '-video_size','640x240','-framerate','30','-i','pipe:0',
        '-vf','scale=960:720:flags=neighbor,setsar=1,format=yuv420p',
        '-c:v','libx264','-preset','veryfast','-crf','14',str(silent)],
        stdin=subprocess.PIPE)
    # Enter the field with Z and travel to the open cove on Route 49 North.
    # Look up, open Island Time, choose Falling Stars with C-Up and apply.
    travel=n64.inputs(['coast'])[:12]+['38,20,23','122']
    select=['10,3','16','12,22','26','10,20','46','10,0']
    watch=['65','90','20,23','77','30,22','110','10,23','145']
    tick=frames=0
    try:
        for j,group in enumerate(travel+select+watch):
            vi,*keys=map(int,group.split(','))
            for _ in range(vi):
                if j==len(travel)+len(select) and tick==0:skip=n64.audio_out.tell()//4
                frame=n64.advance(set(keys))
                if j<len(travel)+len(select):continue
                if tick%2==0:
                    raw,w,h,pitch=frame
                    assert (w,h,pitch,n64.pix)==(640,240,2560,1)
                    encoder.stdin.write(raw)
                    frames+=1
                tick+=1
            if j>=len(travel)-1:
                save_picture(out/f'{j:02}.png',frame)
                print(j,group,frames,flush=True)
        refresh,rate=n64.timing()
    finally:
        encoder.stdin.close()
        n64.finish()
    assert encoder.wait()==0
    hz=round(rate*60/refresh)
    seconds=frames/30
    drift=(audio.stat().st_size//4-skip)/hz-seconds
    assert abs(drift)<.12,drift
    subprocess.run(['ffmpeg','-loglevel','error','-y','-i',str(silent),
                    '-f','s16le','-ar',str(hz),'-ac','2','-skip_initial_bytes',str(skip*4),
                    '-i',str(audio),'-codec:v','copy','-c:a','aac','-b:a','128k',
                    '-ar','44100','-af','apad','-t',f'{seconds:.6f}','-movflags','+faststart',
                    str(movie)],check=True)
    print(movie,frames,'frames, drift',round(drift,5))


if __name__=='__main__':
    record()
