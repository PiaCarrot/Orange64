"""Load an isolated save on a release cartridge and drive ordinary controls.

After 'make build/expedition IslandWalker64.z64':
    python3 tests/expedition.py gym-door "door 9 7" 90 12,0 104
    python3 tests/expedition.py rocket rocket 50 18,7 80
Set IW_FILM=1 to record the sequence with the emulator's own audio.
"""
import os
from pathlib import Path
import subprocess
import sys

from cart_restart import install_flash
import n64
from record import save_picture

def record(label, setup, steps):
    assert label and label.replace("-","").replace("_","").isalnum()
    out=Path(os.getenv("IW_REPLAY_DIR","build/expeditions"))/label
    out.mkdir(exist_ok=True,parents=True)
    data=subprocess.check_output(["build/expedition",*setup.split()])
    # The host fixture uses seconds since midnight. n64.local_clock
    # instead takes a wall clock string. Keep its optional RTC separate.
    if os.getenv("IW_TIME","").isdigit():os.environ.pop("IW_TIME")
    assert len(data)==128*1024
    flash=out/"fixture.flash"
    flash.write_bytes(data)
    song=out/"game.raw"
    silent=out/"video.mp4"
    film=os.getenv("IW_FILM")=="1"
    period=int(os.getenv("IW_STILLS","0"))
    play=None
    if film:
        play=subprocess.Popen(["ffmpeg","-loglevel","error","-y","-f","rawvideo",
                  "-pixel_format","bgr0","-framerate","30","-video_size","640x240",
                  "-i","pipe:0","-vf","scale=960:720:flags=neighbor,setsar=1,format=yuv420p",
                  "-c:v","libx264","-preset","veryfast","-crf","15",str(silent)],stdin=subprocess.PIPE)
    n64.start(os.getenv("IW_ROM","IslandWalker64.z64"),song if film else None)
    install_flash(flash)
    tick=frames=skip=0
    try:
        for _ in range(156):n64.advance(set())
        for _ in range(12):n64.advance({0})
        for _ in range(int(os.getenv("IW_LEAD","62"))):n64.advance(set())
        if film:skip=n64.audio_out.tell()
        for j,group in enumerate(steps):
            vi,*keys=map(int,group.split(","))
            assert vi>0
            for _ in range(vi):
                frame=n64.advance(set(keys))
                if period and tick%period==0:save_picture(out/f"view-{tick:04d}.png",frame)
                if film and not tick%2:
                    raw,w,h,pitch=frame
                    assert (w,h,pitch,n64.pix)==(640,240,2560,1)
                    play.stdin.write(raw)
                    frames+=1
                tick+=1
            save_picture(out/f"{j:02d}.png",frame)
        refresh,rate=n64.timing()
    finally:
        if play:play.stdin.close()
        n64.finish()
    if film:
        assert play.wait()==0
        hz=round(rate*60/refresh)
        duration=frames/30
        assert abs((song.stat().st_size-skip)/4/hz-duration)<.12
        subprocess.run(["ffmpeg","-loglevel","error","-y","-i",str(silent),"-f","s16le",
                    "-ar",str(hz),"-ac","2","-skip_initial_bytes",str(skip),"-i",str(song),
                    "-c:v","copy","-c:a","aac","-b:a","128k","-ar","44100","-af","apad",
                    "-t",f"{duration:.6f}","-movflags","+faststart",str(out/(label+".mp4"))],check=True)
    print(label,tick,"refreshes",len(steps),"stills",frames,"video frames")

if __name__=="__main__":record(sys.argv[1],sys.argv[2],sys.argv[3:])
